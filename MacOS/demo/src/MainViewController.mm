#import "MainViewController.h"

#import <Cocoa/Cocoa.h>

#include <float.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "DemoConfig.h"
#include "EffectController.h"
#include "EffectUserId.h"
#include "SceneCatalog.h"
#include "UserSigClient.h"

/* ------------------------------------------------------------ helpers */

static NSString* ToNSString(const std::string& value) {
    return [NSString stringWithUTF8String:value.c_str()] ?: @"";
}

static NSString* ToNSString(const std::wstring& value) {
    if (value.empty()) return @"";
    return [[NSString alloc] initWithBytes:value.data()
                                   length:value.size() * sizeof(wchar_t)
                                 encoding:NSUTF32LittleEndianStringEncoding]
        ?: @"";
}

static std::string ToStdString(NSString* value) {
    return value == nil ? std::string() : std::string(value.UTF8String ?: "");
}

static NSString* StateText(TCloudEffectTaskState state) {
    switch (state) {
        case TCloudEffectTaskState::IDLE: return @"未开始";
        case TCloudEffectTaskState::CREATING: return @"创建任务中";
        case TCloudEffectTaskState::INITIALIZING: return @"等待开播（最长 90 秒）";
        case TCloudEffectTaskState::ACTIVE: return @"特效已生效（计费中）";
        case TCloudEffectTaskState::ENDING: return @"正在停止";
        case TCloudEffectTaskState::ENDED: return @"已结束";
        case TCloudEffectTaskState::FAILED: return @"失败";
        default: return @"未知状态";
    }
}

static NSString* ErrorHint(TCloudEffectErrorCode code) {
    switch (code) {
        case TCloudEffectErrorCode::SERVICE_UNAVAILABLE: return @"服务暂不可用（可重试）";
        case TCloudEffectErrorCode::SIGNATURE_INVALID: return @"签名无效或已过期";
        case TCloudEffectErrorCode::INVALID_REQUEST: return @"参数不合法";
        case TCloudEffectErrorCode::CONCURRENCY_LIMIT: return @"并发超限";
        case TCloudEffectErrorCode::RESOURCE_UNAVAILABLE: return @"服务端资源未就绪（可重试）";
        case TCloudEffectErrorCode::SESSION_NOT_FOUND: return @"任务不存在（已结束或回收）";
        default: return @"未知错误码";
    }
}

static NSImage* PlaceholderImage() {
    static NSImage* image = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        image = [NSImage imageWithSize:NSMakeSize(48, 48)
                               flipped:NO
                        drawingHandler:^BOOL(NSRect rect) {
                            [[NSColor colorWithWhite:0.22 alpha:1.0] setFill];
                            [[NSBezierPath bezierPathWithRoundedRect:rect xRadius:6 yRadius:6] fill];
                            return YES;
                        }];
    });
    return image;
}

/* -------------------------------------------------- effect listener glue */

@interface MainViewController (EffectCallbacks)
- (void)effectStateChanged:(TCloudEffectTaskState)state;
- (void)effectFailed:(const std::string&)message error:(const TCloudEffectError&)error;
- (void)effectLogged:(const std::string&)line;
@end

class EffectListener : public EffectController::Listener {
public:
    __weak MainViewController* owner = nil;

    void OnState(TCloudEffectTaskState state) override { [owner effectStateChanged:state]; }
    void OnError(const std::string& message, const TCloudEffectError& error) override {
        [owner effectFailed:message error:error];
    }
    void OnLog(const std::string& line) override { [owner effectLogged:line]; }
};

/* ---------------------------------------------------------------- view */

@interface MainViewController () <NSTableViewDataSource, NSTableViewDelegate>
@property(nonatomic, strong) TrtcManager* trtc;
@property(nonatomic, strong) NSView* localRender;
@property(nonatomic, strong) NSView* defaultRender;
@property(nonatomic, strong) NSView* effectRender;
@property(nonatomic, strong) NSSegmentedControl* streamSwitch;
@property(nonatomic, strong) NSButton* startButton;
@property(nonatomic, strong) NSButton* stopButton;
@property(nonatomic, strong) NSButton* applyButton;
@property(nonatomic, strong) NSButton* clearButton;
@property(nonatomic, strong) NSPopUpButton* categoryPopup;
@property(nonatomic, strong) NSTableView* sceneTable;
@property(nonatomic, strong) NSScrollView* sceneScroll;
@property(nonatomic, strong) NSTextView* logView;
@property(nonatomic, strong) NSTextField* stateLabel;
@property(nonatomic, strong) NSTextField* infoLabel;
@property(nonatomic, strong) NSTimer* timer;
@property(nonatomic, copy) NSString* configPath;
@end

@implementation MainViewController {
    DemoConfig _config;
    BOOL _configValid;
    BOOL _sessionStarting;
    BOOL _inRoom;
    BOOL _subInRoom;
    BOOL _exiting;
    BOOL _effectActive;
    BOOL _effectVideoAvailable;
    BOOL _defaultVideoAvailable;
    BOOL _shuttingDown;

    std::string _sdkAppId;
    std::string _viewerId;
    std::shared_ptr<const std::map<std::string, std::string>> _sigCache;
    std::unique_ptr<EffectController> _effect;
    std::unique_ptr<EffectListener> _effectListener;

    NSInteger _selectedCategory;
    std::vector<int> _visibleIndexes;
    NSMutableDictionary<NSString*, NSImage*>* _thumbs;
    NSMutableSet<NSString*>* _loadingThumbs;
}

- (instancetype)init {
    self = [super initWithNibName:nil bundle:nil];
    if (self) {
        _selectedCategory = 0;
        _thumbs = [NSMutableDictionary dictionary];
        _loadingThumbs = [NSMutableSet set];
    }
    return self;
}

- (void)dealloc {
    [self shutdown];
}

/* ------------------------------------------------------------- layout */

- (NSBox*)makeVideoBoxWithTitle:(NSString*)title render:(NSView**)outRender {
    NSBox* box = [[NSBox alloc] init];
    box.title = title;
    box.titlePosition = NSAtTop;
    box.boxType = NSBoxPrimary;
    box.contentViewMargins = NSMakeSize(2, 2);
    box.translatesAutoresizingMaskIntoConstraints = NO;
    box.contentView.wantsLayer = YES;
    box.contentView.layer.masksToBounds = YES;

    NSView* render = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 436, 236)];
    render.translatesAutoresizingMaskIntoConstraints = NO;
    render.wantsLayer = YES;
    render.layer.backgroundColor = NSColor.blackColor.CGColor;
    [box.contentView addSubview:render];
    [NSLayoutConstraint activateConstraints:@[
        [render.leadingAnchor constraintEqualToAnchor:box.contentView.leadingAnchor],
        [render.trailingAnchor constraintEqualToAnchor:box.contentView.trailingAnchor],
        [render.topAnchor constraintEqualToAnchor:box.contentView.topAnchor],
        [render.bottomAnchor constraintEqualToAnchor:box.contentView.bottomAnchor],
    ]];
    *outRender = render;
    return box;
}

- (NSTextField*)makeLabel:(NSString*)text bold:(BOOL)bold {
    NSTextField* label = [NSTextField labelWithString:text];
    label.translatesAutoresizingMaskIntoConstraints = NO;
    label.lineBreakMode = NSLineBreakByTruncatingTail;
    if (bold) label.font = [NSFont boldSystemFontOfSize:13.0];
    return label;
}

- (NSStackView*)horizontalStack:(NSArray<NSView*>*)views {
    NSStackView* stack = [NSStackView stackViewWithViews:views];
    stack.orientation = NSUserInterfaceLayoutOrientationHorizontal;
    stack.spacing = 8;
    stack.alignment = NSLayoutAttributeCenterY;
    return stack;
}

- (void)loadView {
    NSView* root = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 1280, 800)];
    root.wantsLayer = YES;
    root.layer.backgroundColor = NSColor.windowBackgroundColor.CGColor;
    self.view = root;

    NSView* localRender = nil;
    NSView* defaultRender = nil;
    NSBox* localBox = [self makeVideoBoxWithTitle:@"本地预览（anchor 推流）" render:&localRender];
    NSBox* stageBox = [self makeVideoBoxWithTitle:@"观众视角（默认流 / AI 流）"
                                           render:&defaultRender];
    self.localRender = localRender;
    self.defaultRender = defaultRender;
    _effectRender = [[NSView alloc] initWithFrame:_defaultRender.frame];
    _effectRender.translatesAutoresizingMaskIntoConstraints = NO;
    _effectRender.wantsLayer = YES;
    _effectRender.layer.backgroundColor = NSColor.blackColor.CGColor;
    _effectRender.hidden = YES;
    [stageBox.contentView addSubview:_effectRender];
    [NSLayoutConstraint activateConstraints:@[
        [_effectRender.leadingAnchor constraintEqualToAnchor:stageBox.contentView.leadingAnchor],
        [_effectRender.trailingAnchor constraintEqualToAnchor:stageBox.contentView.trailingAnchor],
        [_effectRender.topAnchor constraintEqualToAnchor:stageBox.contentView.topAnchor],
        [_effectRender.bottomAnchor constraintEqualToAnchor:stageBox.contentView.bottomAnchor],
    ]];

    [root addSubview:localBox];
    [root addSubview:stageBox];

    // Right panel.
    NSStackView* panel = [[NSStackView alloc] init];
    panel.orientation = NSUserInterfaceLayoutOrientationVertical;
    panel.alignment = NSLayoutAttributeLeading;
    panel.distribution = NSStackViewDistributionFill;
    panel.spacing = 8;
    panel.edgeInsets = NSEdgeInsetsMake(10, 10, 10, 10);
    panel.translatesAutoresizingMaskIntoConstraints = NO;
    [root addSubview:panel];

    NSTextField* panelTitle = [self makeLabel:@"AI 特效" bold:YES];

    _startButton = [NSButton buttonWithTitle:@"开始（进房 + 推流）"
                                     target:self
                                     action:@selector(onStart:)];
    _stopButton = [NSButton buttonWithTitle:@"停止并退房" target:self action:@selector(onStop:)];
    NSStackView* buttons = [self horizontalStack:@[_startButton, _stopButton]];

    _stateLabel = [self makeLabel:@"未开始" bold:YES];
    _infoLabel = [self makeLabel:@"taskId=- 剩余=- 秒" bold:NO];

    _categoryPopup = [[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    _categoryPopup.translatesAutoresizingMaskIntoConstraints = NO;
    _categoryPopup.target = self;
    _categoryPopup.action = @selector(onCategoryChanged:);

    _sceneTable = [[NSTableView alloc] initWithFrame:NSZeroRect];
    _sceneTable.headerView = nil;
    _sceneTable.rowHeight = 56;
    _sceneTable.intercellSpacing = NSMakeSize(0, 4);
    _sceneTable.selectionHighlightStyle = NSTableViewSelectionHighlightStyleRegular;
    _sceneTable.dataSource = self;
    _sceneTable.delegate = self;
    _sceneTable.target = self;
    _sceneTable.doubleAction = @selector(onApply:);
    NSTableColumn* column = [[NSTableColumn alloc] initWithIdentifier:@"scene"];
    column.width = 280;
    [_sceneTable addTableColumn:column];

    _sceneScroll = [[NSScrollView alloc] initWithFrame:NSZeroRect];
    _sceneScroll.translatesAutoresizingMaskIntoConstraints = NO;
    _sceneScroll.hasVerticalScroller = YES;
    _sceneScroll.borderType = NSBezelBorder;
    _sceneScroll.documentView = _sceneTable;
    [_sceneScroll setContentHuggingPriority:NSLayoutPriorityDefaultLow
                             forOrientation:NSLayoutConstraintOrientationVertical];

    _streamSwitch = [NSSegmentedControl segmentedControlWithLabels:@[ @"默认流", @"AI 流" ]
                                                      trackingMode:NSSegmentSwitchTrackingSelectOne
                                                            target:self
                                                            action:@selector(onStreamSwitch:)];
    _streamSwitch.translatesAutoresizingMaskIntoConstraints = NO;
    _streamSwitch.selectedSegment = 0;

    _applyButton = [NSButton buttonWithTitle:@"应用场景" target:self action:@selector(onApply:)];
    _clearButton = [NSButton buttonWithTitle:@"清除特效" target:self action:@selector(onClear:)];
    NSStackView* sceneButtons = [self horizontalStack:@[ _applyButton, _clearButton ]];

    for (NSView* view in @[ panelTitle, buttons, _stateLabel, _infoLabel, _categoryPopup,
                            _sceneScroll, _streamSwitch, sceneButtons ]) {
        [panel addArrangedSubview:view];
    }

    // Log view.
    _logView = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 1000, 220)];
    _logView.editable = NO;
    _logView.selectable = YES;
    _logView.font = [NSFont monospacedSystemFontOfSize:12 weight:NSFontWeightRegular];
    _logView.textColor = NSColor.labelColor;
    _logView.autoresizingMask = NSViewWidthSizable;
    _logView.minSize = NSMakeSize(0, 0);
    _logView.maxSize = NSMakeSize(FLT_MAX, FLT_MAX);
    _logView.verticallyResizable = YES;
    _logView.textContainer.widthTracksTextView = YES;

    NSScrollView* logScroll = [[NSScrollView alloc] initWithFrame:NSZeroRect];
    logScroll.translatesAutoresizingMaskIntoConstraints = NO;
    logScroll.hasVerticalScroller = YES;
    logScroll.borderType = NSBezelBorder;
    logScroll.documentView = _logView;
    [root addSubview:logScroll];

    [NSLayoutConstraint activateConstraints:@[
        [localBox.leadingAnchor constraintEqualToAnchor:root.leadingAnchor constant:16],
        [localBox.topAnchor constraintEqualToAnchor:root.topAnchor constant:16],
        [localBox.widthAnchor constraintEqualToConstant:440],
        [localBox.heightAnchor constraintEqualToConstant:260],

        [stageBox.leadingAnchor constraintEqualToAnchor:localBox.trailingAnchor constant:12],
        [stageBox.topAnchor constraintEqualToAnchor:root.topAnchor constant:16],
        [stageBox.widthAnchor constraintEqualToConstant:440],
        [stageBox.heightAnchor constraintEqualToConstant:260],

        [panel.leadingAnchor constraintEqualToAnchor:stageBox.trailingAnchor constant:12],
        [panel.topAnchor constraintEqualToAnchor:root.topAnchor constant:16],
        [panel.trailingAnchor constraintEqualToAnchor:root.trailingAnchor constant:-16],
        [panel.bottomAnchor constraintEqualToAnchor:root.bottomAnchor constant:-16],
        [panel.widthAnchor constraintGreaterThanOrEqualToConstant:300],

        [logScroll.leadingAnchor constraintEqualToAnchor:root.leadingAnchor constant:16],
        [logScroll.trailingAnchor constraintEqualToAnchor:panel.leadingAnchor constant:-12],
        [logScroll.bottomAnchor constraintEqualToAnchor:root.bottomAnchor constant:-16],
        [logScroll.topAnchor constraintEqualToAnchor:localBox.bottomAnchor constant:12],
        [logScroll.heightAnchor constraintGreaterThanOrEqualToConstant:120],

        [_stateLabel.widthAnchor constraintEqualToAnchor:panel.widthAnchor constant:-20],
        [_infoLabel.widthAnchor constraintEqualToAnchor:panel.widthAnchor constant:-20],
        [_categoryPopup.widthAnchor constraintEqualToAnchor:panel.widthAnchor constant:-20],
        [_sceneScroll.widthAnchor constraintEqualToAnchor:panel.widthAnchor constant:-20],
        [_streamSwitch.widthAnchor constraintEqualToAnchor:panel.widthAnchor constant:-20],
        [_sceneScroll.heightAnchor constraintGreaterThanOrEqualToConstant:160],
    ]];

    [self buildCategoryPopup];
}

/* ------------------------------------------------------------- config */

- (void)viewDidLoad {
    [super viewDidLoad];
    self.trtc = [[TrtcManager alloc] init];
    self.trtc.delegate = self;

    [self loadConfig];

    __weak MainViewController* weakSelf = self;
    self.timer = [NSTimer scheduledTimerWithTimeInterval:1.0
                                                 repeats:YES
                                                   block:^(NSTimer* timer) {
                                                       [weakSelf updateInfo];
                                                   }];
    [self updateButtons];
    [self updateInfo];
}

- (void)loadConfig {
    NSString* execDir =
        [[[NSBundle mainBundle] bundlePath] stringByDeletingLastPathComponent];
    NSArray<NSString*>* candidates = @[
        [execDir stringByAppendingPathComponent:@"demo.ini"],
        @"demo.ini",
        [[NSBundle mainBundle] pathForResource:@"demo" ofType:@"ini"] ?: @""
    ];

    NSString* found = nil;
    for (NSString* candidate in candidates) {
        if (candidate.length > 0 &&
            [[NSFileManager defaultManager] fileExistsAtPath:candidate]) {
            found = candidate;
            break;
        }
    }
    if (found == nil) {
        [self logError:@"找不到 demo.ini（应在 .app 同目录或 Contents/Resources 下）"];
        _configValid = NO;
        return;
    }
    self.configPath = found;
    [self log:@"配置文件：%@", found];

    std::string error;
    _configValid = DemoConfig::Load(ToStdString(found), &_config, &error);
    if (!_configValid) {
        [self logError:@"配置不合法：%@", ToNSString(error)];
        [self showAlert:@"配置不完整" message:ToNSString(error)];
        return;
    }
    [self log:@"roomId=%@ anchor=%@ effect=%@", ToNSString(_config.roomId),
             ToNSString(_config.anchorId), ToNSString(_config.effectUserId)];
    [self log:@"服务区域=%@", _config.region == 1 ? @"全球" : @"中国大陆"];
    [self log:@"[安全] ⚠️ demo 使用本地 SecretKey 签名，仅用于调试；生产环境请由业务服务器签发 userSig"];
}

/* --------------------------------------------------------------- UI */

- (void)buildCategoryPopup {
    [_categoryPopup removeAllItems];
    const std::vector<scenes::Category>& categories = scenes::Categories();
    for (const scenes::Category& category : categories) {
        [_categoryPopup addItemWithTitle:ToNSString(category.label)];
    }
    _selectedCategory = 0;
    if (_categoryPopup.numberOfItems > 0) [_categoryPopup selectItemAtIndex:0];
    [self rebuildSceneList];
}

- (void)rebuildSceneList {
    _visibleIndexes.clear();
    const std::vector<scenes::Category>& categories = scenes::Categories();
    if (_selectedCategory >= 0 && (size_t)_selectedCategory < categories.size()) {
        for (int i : scenes::VisibleIndexes(categories[_selectedCategory])) {
            _visibleIndexes.push_back(i);
        }
    }
    [_sceneTable reloadData];
    [self updateButtons];
}

- (void)updateButtons {
    _startButton.enabled = _configValid && !_inRoom && !_sessionStarting && !_exiting;
    _stopButton.enabled = _inRoom || _sessionStarting;
    _categoryPopup.enabled = _inRoom;
    _sceneTable.enabled = _inRoom;
    _applyButton.enabled = _inRoom && _sceneTable.selectedRow >= 0;
    _clearButton.enabled = _effect != nullptr;
    _streamSwitch.enabled = _inRoom;
}

- (void)updateInfo {
    if (_effect && _effect->IsValid()) {
        _stateLabel.stringValue = StateText(_effect->State());
        NSString* taskId = ToNSString(_effect->TaskId());
        if (taskId.length == 0) taskId = @"-";
        _infoLabel.stringValue =
            [NSString stringWithFormat:@"taskId=%@  剩余=%lld 秒", taskId,
                                       _effect->RemainingSeconds()];
    } else {
        _stateLabel.stringValue = _inRoom ? @"已进房（未建任务）" : @"未开始";
        _infoLabel.stringValue = @"taskId=- 剩余=- 秒";
    }
    [self updateButtons];
}

- (void)showAlert:(NSString*)title message:(NSString*)message {
    NSAlert* alert = [[NSAlert alloc] init];
    alert.messageText = title;
    alert.informativeText = message ?: @"";
    alert.alertStyle = NSAlertStyleWarning;
    [alert runModal];
}

/* -------------------------------------------------------------- log */

- (void)appendLog:(NSString*)text color:(NSColor*)color {
    if (text == nil) return;
    if (![NSThread isMainThread]) {
        dispatch_async(dispatch_get_main_queue(), ^{
            [self appendLog:text color:color];
        });
        return;
    }
    static NSDateFormatter* formatter = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        formatter = [[NSDateFormatter alloc] init];
        formatter.dateFormat = @"HH:mm:ss";
    });
    NSString* line =
        [NSString stringWithFormat:@"[%@] %@\n", [formatter stringFromDate:[NSDate date]], text];
    NSAttributedString* attributed = [[NSAttributedString alloc]
        initWithString:line
            attributes:@{
                NSFontAttributeName : [NSFont monospacedSystemFontOfSize:12
                                                                  weight:NSFontWeightRegular],
                NSForegroundColorAttributeName : color ?: NSColor.labelColor
            }];
    [_logView.textStorage appendAttributedString:attributed];
    [_logView scrollRangeToVisible:NSMakeRange(_logView.string.length, 0)];
}

- (void)log:(NSString*)format, ... {
    va_list args;
    va_start(args, format);
    NSString* text = [[NSString alloc] initWithFormat:format arguments:args];
    va_end(args);
    [self appendLog:text color:NSColor.labelColor];
}

- (void)logError:(NSString*)format, ... {
    va_list args;
    va_start(args, format);
    NSString* text = [[NSString alloc] initWithFormat:format arguments:args];
    va_end(args);
    [self appendLog:text color:NSColor.systemRedColor];
}

/* ------------------------------------------------------------ session */

- (void)onStart:(id)sender {
    if (!_configValid) {
        [self showAlert:@"配置不完整" message:@"请先填写 demo.ini"];
        return;
    }
    if (_inRoom || _sessionStarting || _exiting) return;

    _sessionStarting = YES;
    [self updateButtons];
    [self log:@"正在本地生成 userSig（主播 / 特效 / 观众）…"];

    DemoConfig config = _config;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        UserSigCredentials anchor = FetchUserSig(config, config.anchorId);
        if (anchor.userSig.empty()) {
            [self finishStartError:ToNSString(anchor.error)];
            return;
        }
        UserSigCredentials effect = FetchUserSig(config, config.effectUserId);
        if (effect.userSig.empty()) {
            [self finishStartError:ToNSString(effect.error)];
            return;
        }
        std::string viewerId = effectid::MakeViewerUserId(config.roomId);
        UserSigCredentials viewer = FetchUserSig(config, viewerId);
        if (viewer.userSig.empty()) {
            [self finishStartError:ToNSString(viewer.error)];
            return;
        }

        std::string appId = anchor.appId.empty() ? config.sdkAppId : anchor.appId;
        if (appId.empty()) {
            [self finishStartError:@"没拿到 sdkAppId：请检查签发接口响应或 demo.ini"];
            return;
        }

        std::map<std::string, std::string> cache;
        cache[config.anchorId] = anchor.userSig;
        cache[config.effectUserId] = effect.userSig;
        cache[viewerId] = viewer.userSig;
        std::shared_ptr<const std::map<std::string, std::string>> snapshot =
            std::make_shared<const std::map<std::string, std::string>>(std::move(cache));

        dispatch_async(dispatch_get_main_queue(), ^{
            _sdkAppId = appId;
            _viewerId = viewerId;
            _sigCache = snapshot;
            [self beginTrtcWithAppId:appId viewerId:viewerId];
        });
    });
}

- (void)finishStartError:(NSString*)message {
    if (![NSThread isMainThread]) {
        dispatch_async(dispatch_get_main_queue(), ^{
            [self finishStartError:message];
        });
        return;
    }
    _sessionStarting = NO;
    [self updateButtons];
    [self logError:@"启动失败：%@", message];
    [self showAlert:@"UserSig 获取失败" message:message];
}

- (void)beginTrtcWithAppId:(std::string)appId viewerId:(std::string)viewerId {
    if (!_sigCache) {
        [self finishStartError:@"签名缓存为空"];
        return;
    }
    auto anchor = _sigCache->find(_config.anchorId);
    auto effect = _sigCache->find(_config.effectUserId);
    auto viewer = _sigCache->find(viewerId);
    if (anchor == _sigCache->end() || effect == _sigCache->end() || viewer == _sigCache->end()) {
        [self finishStartError:@"签名缓存缺少身份"];
        return;
    }

    NSString* error = nil;
    BOOL ok = [self.trtc startWithAppId:ToNSString(appId)
                                 roomId:ToNSString(_config.roomId)
                               anchorId:ToNSString(_config.anchorId)
                              anchorSig:ToNSString(anchor->second)
                               viewerId:ToNSString(viewerId)
                              viewerSig:ToNSString(viewer->second)
                              localView:_localRender
                                  error:&error];
    if (!ok) {
        [self finishStartError:error ?: @"启动 TRTC 失败"];
        return;
    }
    _exiting = NO;
    [self log:@"已请求进房，等待 onEnterRoom…"];
}

- (void)onStop:(id)sender {
    [self stopSession];
}

- (void)stopSession {
    _sessionStarting = NO;
    _exiting = _inRoom;
    _inRoom = NO;
    _subInRoom = NO;
    [self clearEffect];
    [self.trtc stop];
    [self log:@"已请求退房"];
    [self updateButtons];
    [self updateInfo];
}

/* ------------------------------------------------------------- effect */

- (void)startEffectWithImage:(NSString*)imageUrl editingType:(int)editingType {
    if (!_inRoom) {
        [self log:@"尚未进房，稍后再试"];
        return;
    }
    if (imageUrl.length == 0) {
        [self log:@"参考图为空"];
        return;
    }

    if (_effect && _effect->IsValid()) {
        const TCloudEffectTaskState state = _effect->State();
        if (state == TCloudEffectTaskState::ENDED || state == TCloudEffectTaskState::FAILED) {
            [self log:@"上一个任务已结束，重新创建"];
            [self clearEffect];
        } else {
            const TCloudEffectUpdateResult result =
                _effect->Update(ToStdString(imageUrl), editingType);
            switch (result) {
                case TCloudEffectUpdateResult::ACCEPTED:
                    [self log:@"换图请求已接受（不代表画面已切换）"];
                    break;
                case TCloudEffectUpdateResult::NOT_READY:
                    [self log:@"任务还没开播，稍后再试"];
                    break;
                case TCloudEffectUpdateResult::REJECTED:
                    [self logError:@"参考图不合法：需要公网 http(s) 图片"];
                    break;
                case TCloudEffectUpdateResult::RELEASED:
                    [self log:@"任务已结束，请重新开始"];
                    break;
            }
            [self showSegment:1];
            return;
        }
    }

    auto cache = _sigCache;
    EffectController::Config config;
    config.appId = _sdkAppId;
    config.roomId = _config.roomId;
    config.anchorId = _config.anchorId;
    config.effectUserId = _config.effectUserId;
    config.imageUrl = ToStdString(imageUrl);
    config.editingType = editingType;
    config.moderation = _config.moderation;
    config.region = _config.region;
    config.userSigProvider = [cache](const std::string& userId) -> std::string {
        if (!cache) return std::string();
        const auto it = cache->find(userId);
        return it == cache->end() ? std::string() : it->second;
    };

    auto listener = std::make_unique<EffectListener>();
    listener->owner = self;
    auto controller = std::make_unique<EffectController>();

    std::string error;
    if (!controller->Create(config, listener.get(), &error)) {
        [self logError:@"创建特效客户端失败：%@", ToNSString(error)];
        [self showAlert:@"云特效客户端创建失败" message:ToNSString(error)];
        return;
    }
    _effectListener = std::move(listener);
    _effect = std::move(controller);
    [self log:@"创建任务，参考图=%@", imageUrl];
    _effect->Start();
    [self updateInfo];
}

- (void)clearEffect {
    if (_effect) {
        _effect->Destroy();
        _effect.reset();
    }
    _effectListener.reset();
    _effectActive = NO;
    _effectVideoAvailable = NO;
    [self.trtc stopRemoteView:ToNSString(_config.effectUserId)];
    _effectRender.hidden = YES;
    _defaultRender.hidden = NO;
    _streamSwitch.selectedSegment = 0;
    [self updateInfo];
}

- (void)onApply:(id)sender {
    if (!_inRoom) return;
    const NSInteger row = _sceneTable.selectedRow;
    if (row < 0 || (size_t)row >= _visibleIndexes.size()) {
        [self log:@"先在右侧选一个场景"];
        return;
    }
    const std::vector<scenes::Category>& categories = scenes::Categories();
    if (_selectedCategory < 0 || (size_t)_selectedCategory >= categories.size()) return;
    const scenes::Category& category = categories[_selectedCategory];
    const int index = _visibleIndexes[(size_t)row];
    const scenes::Item& item = category.items[(size_t)index];
    [self log:@"场景：%@ / %@", ToNSString(category.label), ToNSString(item.name)];
    [self startEffectWithImage:ToNSString(scenes::SceneUrl(item.path))
                   editingType:category.editingType];
}

- (void)onClear:(id)sender {
    [self clearEffect];
    [self log:@"已清除特效（仍在房间内）"];
}

- (void)onCategoryChanged:(id)sender {
    _selectedCategory = _categoryPopup.indexOfSelectedItem;
    [self rebuildSceneList];
}

- (void)onStreamSwitch:(id)sender {
    [self showSegment:_streamSwitch.selectedSegment];
}

- (void)showSegment:(NSInteger)segment {
    if (segment == 1) {
        if (!_effectVideoAvailable) {
            [self log:@"AI 流尚未就绪"];
            _streamSwitch.selectedSegment = 0;
            segment = 0;
        } else {
            [_trtc startRemoteView:ToNSString(_config.effectUserId) inView:_effectRender];
        }
    }
    if (segment == 0) {
        if (_defaultVideoAvailable) {
            [_trtc startRemoteView:ToNSString(_config.anchorId) inView:_defaultRender];
        }
    }
    _effectRender.hidden = (segment != 1);
    _defaultRender.hidden = (segment == 1);
}

/* ------------------------------------------------------- effect glue */

- (void)effectStateChanged:(TCloudEffectTaskState)state {
    [self log:@"特效状态 → %@", StateText(state)];
    if (state == TCloudEffectTaskState::ACTIVE) {
        _effectActive = YES;
        [self log:@"已开播（计费起点）"];
        if (_effectVideoAvailable) [self showSegment:1];
    } else if (state == TCloudEffectTaskState::ENDED ||
               state == TCloudEffectTaskState::FAILED) {
        _effectActive = NO;
        _effectVideoAvailable = NO;
        _effectRender.hidden = YES;
        _defaultRender.hidden = NO;
        _streamSwitch.selectedSegment = 0;
        [_trtc stopRemoteView:ToNSString(_config.effectUserId)];
    }
    [self updateInfo];
}

- (void)effectFailed:(const std::string&)message error:(const TCloudEffectError&)error {
    NSString* detail =
        error.getDetail().empty() ? @"" : [@" | " stringByAppendingString:ToNSString(error.getDetail())];
    [self logError:@"特效错误 %d %@ | %@%@", static_cast<int>(error.getCode()),
                     ErrorHint(error.getCode()), ToNSString(message), detail];
}

- (void)effectLogged:(const std::string&)line {
    [self log:@"SDK · %@", ToNSString(line)];
}

/* ------------------------------------------------------ table view */

- (NSInteger)numberOfRowsInTableView:(NSTableView*)tableView {
    return (NSInteger)_visibleIndexes.size();
}

- (NSView*)tableView:(NSTableView*)tableView
    viewForTableColumn:(NSTableColumn*)tableColumn
                   row:(NSInteger)row {
    NSTableCellView* cell = [tableView makeViewWithIdentifier:@"SceneCell" owner:self];
    if (cell == nil) {
        cell = [[NSTableCellView alloc] initWithFrame:NSMakeRect(0, 0, 280, 52)];
        cell.identifier = @"SceneCell";

        NSImageView* imageView = [[NSImageView alloc] initWithFrame:NSMakeRect(4, 4, 48, 48)];
        imageView.imageScaling = NSImageScaleProportionallyUpOrDown;
        imageView.wantsLayer = YES;
        imageView.layer.cornerRadius = 6;
        imageView.layer.masksToBounds = YES;
        [cell addSubview:imageView];
        cell.imageView = imageView;

        NSTextField* textField = [NSTextField labelWithString:@""];
        textField.frame = NSMakeRect(60, 16, 210, 20);
        textField.lineBreakMode = NSLineBreakByTruncatingTail;
        [cell addSubview:textField];
        cell.textField = textField;
    }

    const std::vector<scenes::Category>& categories = scenes::Categories();
    if (_selectedCategory < 0 || (size_t)_selectedCategory >= categories.size()) return cell;
    const scenes::Category& category = categories[_selectedCategory];
    if (row < 0 || (size_t)row >= _visibleIndexes.size()) return cell;
    const scenes::Item& item = category.items[(size_t)_visibleIndexes[(size_t)row]];

    cell.textField.stringValue = ToNSString(item.name);
    NSString* key = ToNSString(scenes::ThumbUrl(item.path));
    NSImage* image = _thumbs[key];
    if (image != nil) {
        cell.imageView.image = image;
    } else {
        cell.imageView.image = PlaceholderImage();
        [self loadThumbnail:key];
    }
    return cell;
}

- (void)tableViewSelectionDidChange:(NSNotification*)notification {
    [self updateButtons];
}

- (void)loadThumbnail:(NSString*)key {
    if (key.length == 0 || _thumbs[key] != nil || [_loadingThumbs containsObject:key]) return;
    [_loadingThumbs addObject:key];
    NSURL* url = [NSURL URLWithString:key];
    if (url == nil) return;
    __weak MainViewController* weakSelf = self;
    NSURLSessionDataTask* task = [[NSURLSession sharedSession]
        dataTaskWithURL:url
      completionHandler:^(NSData* data, NSURLResponse* response, NSError* error) {
          NSImage* image = data != nil ? [[NSImage alloc] initWithData:data] : nil;
          dispatch_async(dispatch_get_main_queue(), ^{
              MainViewController* strongSelf = weakSelf;
              if (strongSelf == nil) return;
              [strongSelf->_loadingThumbs removeObject:key];
              if (image != nil) {
                  strongSelf->_thumbs[key] = image;
                  [strongSelf->_sceneTable reloadData];
              }
          });
      }];
    [task resume];
}

/* -------------------------------------------------- TrtcManagerDelegate */

- (void)trtcManager:(TrtcManager*)manager didEnterMainRoom:(NSInteger)result {
    if (result > 0) {
        _sessionStarting = NO;
        _inRoom = YES;
        _exiting = NO;
        [self log:@"进房成功（%ld ms）", (long)result];
        [self updateInfo];
        if (!_config.imageUrl.empty() && _config.editingType >= 1) {
            [self startEffectWithImage:ToNSString(_config.imageUrl)
                           editingType:_config.editingType];
        } else {
            [self log:@"已进房。请在右侧选一个场景，再点「应用场景」开始特效"];
        }
    } else {
        _sessionStarting = NO;
        _inRoom = NO;
        [self logError:@"进房失败（%ld）", (long)result];
        [self showAlert:@"进房失败" message:@"请检查 SDKAppId、房间号与 userSig。"];
        [self updateButtons];
    }
}

- (void)trtcManager:(TrtcManager*)manager didExitMainRoom:(NSInteger)reason {
    [self log:@"已退房（reason=%ld）", (long)reason];
    _inRoom = NO;
    _sessionStarting = NO;
    _exiting = NO;
    _subInRoom = NO;
    _defaultVideoAvailable = NO;
    _defaultRender.hidden = NO;
    _effectRender.hidden = YES;
    [self updateInfo];
}

- (void)trtcManager:(TrtcManager*)manager didEnterSubRoom:(NSInteger)result {
    if (result > 0) {
        _subInRoom = YES;
        [self log:@"观众实例进房成功（%ld ms）", (long)result];
    } else {
        [self logError:@"观众实例进房失败（%ld）", (long)result];
    }
}

- (void)trtcManager:(TrtcManager*)manager
    userVideoAvailable:(NSString*)userId
              available:(BOOL)available
              isSubCloud:(BOOL)isSubCloud {
    if (!isSubCloud) return;
    NSString* anchorId = ToNSString(_config.anchorId);
    NSString* effectId = ToNSString(_config.effectUserId);

    if ([userId isEqualToString:anchorId]) {
        _defaultVideoAvailable = available;
        if (available) {
            [self log:@"主播默认流已可用"];
            [self.trtc startRemoteView:userId inView:_defaultRender];
            if (_streamSwitch.selectedSegment == 0) [self showSegment:0];
        } else {
            [self log:@"主播默认流已关闭"];
            if (_streamSwitch.selectedSegment == 0) _defaultRender.hidden = YES;
        }
    } else if ([userId isEqualToString:effectId]) {
        _effectVideoAvailable = available;
        if (available) {
            [self log:@"AI 流已可用"];
            [self.trtc startRemoteView:userId inView:_effectRender];
            if (_effectActive) [self showSegment:1];
        } else {
            [self log:@"AI 流已关闭"];
            _effectRender.hidden = YES;
            _defaultRender.hidden = NO;
            _streamSwitch.selectedSegment = 0;
        }
    }
}

- (void)trtcManager:(TrtcManager*)manager error:(NSInteger)code message:(NSString*)message {
    [self logError:@"TRTC 错误 %ld：%@", (long)code, message ?: @""];
}

/* ----------------------------------------------------------- lifecycle */

- (void)shutdown {
    if (_shuttingDown) return;
    _shuttingDown = YES;
    [_timer invalidate];
    _timer = nil;
    [self clearEffect];
    if (_trtc != nil) {
        _trtc.delegate = nil;
        [_trtc shutdown];
        _trtc = nil;
    }
    _inRoom = NO;
    _sessionStarting = NO;
}

@end
