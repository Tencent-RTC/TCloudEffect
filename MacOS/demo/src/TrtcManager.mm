#import "TrtcManager.h"

#import <Cocoa/Cocoa.h>
#import <TXLiteAVSDK_TRTC_Mac/TRTCCloud.h>

#include <cstdlib>
#include <string>

/** Forwards TRTC callbacks with an `isSubCloud` flag (the delegate has no cloud context). */
@interface TrtcForwarder : NSObject <TRTCCloudDelegate>
@property(nonatomic, weak) TrtcManager* owner;
@property(nonatomic, assign) BOOL isSubCloud;
@end

@interface TrtcManager ()
@property(nonatomic, strong) TRTCCloud* mainCloud;
@property(nonatomic, strong) TRTCCloud* subCloud;
@property(nonatomic, strong) TrtcForwarder* mainForwarder;
@property(nonatomic, strong) TrtcForwarder* subForwarder;
- (void)forwardMainEnter:(NSNumber*)result;
- (void)forwardMainExit:(NSNumber*)reason;
- (void)forwardSubEnter:(NSNumber*)result;
- (void)forwardVideoAvailable:(NSArray*)args;
- (void)forwardError:(NSArray*)args;
@end

@implementation TrtcForwarder

- (void)onEnterRoom:(NSInteger)result {
    TrtcManager* owner = self.owner;
    if (owner == nil) return;
    if (self.isSubCloud) {
        [owner performSelectorOnMainThread:@selector(forwardSubEnter:) withObject:@(result) waitUntilDone:NO];
    } else {
        [owner performSelectorOnMainThread:@selector(forwardMainEnter:) withObject:@(result) waitUntilDone:NO];
    }
}

- (void)onExitRoom:(NSInteger)reason {
    TrtcManager* owner = self.owner;
    if (owner == nil || self.isSubCloud) return;
    [owner performSelectorOnMainThread:@selector(forwardMainExit:) withObject:@(reason) waitUntilDone:NO];
}

- (void)onUserVideoAvailable:(NSString*)userId available:(BOOL)available {
    TrtcManager* owner = self.owner;
    if (owner == nil) return;
    NSArray* args = @[userId ?: @"", @(available), @(self.isSubCloud)];
    [owner performSelectorOnMainThread:@selector(forwardVideoAvailable:) withObject:args waitUntilDone:NO];
}

- (void)onError:(TXLiteAVError)errCode errMsg:(NSString*)errMsg extInfo:(NSDictionary*)extInfo {
    TrtcManager* owner = self.owner;
    if (owner == nil) return;
    NSArray* args = @[@(errCode), errMsg ?: @""];
    [owner performSelectorOnMainThread:@selector(forwardError:) withObject:args waitUntilDone:NO];
}

@end

@implementation TrtcManager {
    BOOL _stopping;
}

- (BOOL)startWithAppId:(NSString*)appId
                roomId:(NSString*)roomId
              anchorId:(NSString*)anchorId
             anchorSig:(NSString*)anchorSig
              viewerId:(NSString*)viewerId
             viewerSig:(NSString*)viewerSig
             localView:(NSView*)localView
                 error:(NSString**)error {
    if (appId.length == 0 || roomId.length == 0 || anchorId.length == 0 ||
        anchorSig.length == 0 || viewerId.length == 0 || viewerSig.length == 0) {
        if (error) *error = @"TRTC 参数不完整（appId / roomId / 身份 / userSig）";
        return NO;
    }
    if (_stopping) {
        if (error) *error = @"正在退出上一场房间，请稍候";
        return NO;
    }
    if (localView == nil) {
        if (error) *error = @"本地预览视图为空";
        return NO;
    }

    [self stop];

    const uint32_t sdkAppId = (uint32_t)[appId longLongValue];
    if (sdkAppId == 0) {
        if (error) *error = @"sdkAppId 不合法";
        return NO;
    }

    self.mainCloud = [TRTCCloud sharedInstance];
    if (self.mainCloud == nil) {
        if (error) *error = @"获取 TRTC 实例失败";
        return NO;
    }

    self.mainForwarder = [[TrtcForwarder alloc] init];
    self.mainForwarder.owner = self;
    self.mainForwarder.isSubCloud = NO;

    self.subForwarder = [[TrtcForwarder alloc] init];
    self.subForwarder.owner = self;
    self.subForwarder.isSubCloud = YES;

    [self.mainCloud addDelegate:self.mainForwarder];

    TRTCVideoEncParam* enc = [[TRTCVideoEncParam alloc] init];
    enc.videoResolution = TRTCVideoResolution_1280_720;
    enc.resMode = TRTCVideoResolutionModeLandscape;
    enc.videoFps = 20;
    enc.videoBitrate = 1500;
    enc.minVideoBitrate = 800;
    [self.mainCloud setVideoEncoderParam:enc];

    TRTCRenderParams* localRender = [[TRTCRenderParams alloc] init];
    localRender.rotation = TRTCVideoRotation_0;
    localRender.fillMode = TRTCVideoFillMode_Fit;
    localRender.mirrorType = TRTCVideoMirrorTypeEnable;
    [self.mainCloud setLocalRenderParams:localRender];

    TRTCParams* mainParams = [[TRTCParams alloc] init];
    mainParams.sdkAppId = sdkAppId;
    mainParams.userId = anchorId;
    mainParams.userSig = anchorSig;
    mainParams.strRoomId = roomId;
    mainParams.role = TRTCRoleAnchor;
    [self.mainCloud enterRoom:mainParams appScene:TRTCAppSceneLIVE];

    [self.mainCloud startLocalPreview:localView];
    [self.mainCloud startLocalAudio:TRTCAudioQualityDefault];

    self.subCloud = [self.mainCloud createSubCloud];
    if (self.subCloud == nil) {
        if (error) *error = @"创建观众子实例失败";
        [self stop];
        return NO;
    }
    [self.subCloud addDelegate:self.subForwarder];

    TRTCParams* subParams = [[TRTCParams alloc] init];
    subParams.sdkAppId = sdkAppId;
    subParams.userId = viewerId;
    subParams.userSig = viewerSig;
    subParams.strRoomId = roomId;
    subParams.role = TRTCRoleAudience;
    [self.subCloud enterRoom:subParams appScene:TRTCAppSceneLIVE];

    return YES;
}

- (void)startRemoteView:(NSString*)userId inView:(NSView*)view {
    if (self.subCloud == nil || userId.length == 0 || view == nil) return;
    TRTCRenderParams* render = [[TRTCRenderParams alloc] init];
    render.rotation = TRTCVideoRotation_0;
    render.fillMode = TRTCVideoFillMode_Fit;
    render.mirrorType = TRTCVideoMirrorTypeDisable;
    [self.subCloud setRemoteRenderParams:userId streamType:TRTCVideoStreamTypeBig params:render];
    [self.subCloud startRemoteView:userId streamType:TRTCVideoStreamTypeBig view:view];
    // The audience instance is in the same process as the anchor; playing remote audio
    // would echo. Video only.
    [self.subCloud muteRemoteAudio:userId mute:YES];
}

- (void)stopRemoteView:(NSString*)userId {
    if (self.subCloud == nil || userId.length == 0) return;
    [self.subCloud stopRemoteView:userId streamType:TRTCVideoStreamTypeBig];
}

- (void)stop {
    _stopping = YES;
    if (self.subCloud != nil) {
        [self.subCloud exitRoom];
        if (self.subForwarder != nil) [self.subCloud removeDelegate:self.subForwarder];
        if (self.mainCloud != nil) [self.mainCloud destroySubCloud:self.subCloud];
        self.subCloud = nil;
        self.subForwarder = nil;
    }
    if (self.mainCloud != nil) {
        // Keep the main cloud and its delegate until onExitRoom, so the UI learns that the
        // room is really gone (and can restart).
        [self.mainCloud exitRoom];
    } else {
        _stopping = NO;
    }
}

- (void)shutdown {
    [self stop];
    [TRTCCloud destroySharedInstance];
}

#pragma mark - main-thread forwarding (called by TrtcForwarder)

- (void)forwardMainEnter:(NSNumber*)result {
    [self.delegate trtcManager:self didEnterMainRoom:result.integerValue];
}

- (void)forwardMainExit:(NSNumber*)reason {
    [self.delegate trtcManager:self didExitMainRoom:reason.integerValue];
    if (self.mainCloud != nil && self.mainForwarder != nil) {
        [self.mainCloud removeDelegate:self.mainForwarder];
    }
    self.mainCloud = nil;
    self.mainForwarder = nil;
    self.subForwarder = nil;
    _stopping = NO;
}

- (void)forwardSubEnter:(NSNumber*)result {
    [self.delegate trtcManager:self didEnterSubRoom:result.integerValue];
}

- (void)forwardVideoAvailable:(NSArray*)args {
    if (args.count < 3) return;
    [self.delegate trtcManager:self
            userVideoAvailable:args[0]
                      available:[args[1] boolValue]
                      isSubCloud:[args[2] boolValue]];
}

- (void)forwardError:(NSArray*)args {
    if (args.count < 2) return;
    [self.delegate trtcManager:self error:[args[0] integerValue] message:args[1]];
}

@end
