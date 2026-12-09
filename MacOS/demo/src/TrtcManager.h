#pragma once

#import <Foundation/Foundation.h>

@class TrtcManager;
@class NSView;

@protocol TrtcManagerDelegate <NSObject>
- (void)trtcManager:(TrtcManager*)manager didEnterMainRoom:(NSInteger)result;
- (void)trtcManager:(TrtcManager*)manager didExitMainRoom:(NSInteger)reason;
- (void)trtcManager:(TrtcManager*)manager didEnterSubRoom:(NSInteger)result;
- (void)trtcManager:(TrtcManager*)manager
    userVideoAvailable:(NSString*)userId
              available:(BOOL)available
              isSubCloud:(BOOL)isSubCloud;
- (void)trtcManager:(TrtcManager*)manager error:(NSInteger)code message:(NSString*)message;
@end

/**
 * TRTC orchestration for the demo: anchor publishes the local camera/mic, a sub-cloud
 * joins the same room as an audience to subscribe to the anchor's default stream and the
 * effect stream.
 */
@interface TrtcManager : NSObject

@property(nonatomic, weak) id<TrtcManagerDelegate> delegate;

- (BOOL)startWithAppId:(NSString*)appId
                roomId:(NSString*)roomId
              anchorId:(NSString*)anchorId
             anchorSig:(NSString*)anchorSig
              viewerId:(NSString*)viewerId
             viewerSig:(NSString*)viewerSig
             localView:(NSView*)localView
                 error:(NSString**)error;

/** Subscribes to a user on the audience sub-cloud (video only; remote audio is muted). */
- (void)startRemoteView:(NSString*)userId inView:(NSView*)view;
- (void)stopRemoteView:(NSString*)userId;

- (void)stop;
- (void)shutdown;

@end
