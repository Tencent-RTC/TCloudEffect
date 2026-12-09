#import "ViewController.h"
#import "GenerateTestUserSig.h"
#import "DemoConfig.h"
#import <AVFoundation/AVFoundation.h>
#import <TCloudEffect/TCloudEffect.h>

/**
 * 云特效 iOS Demo —— 实时链路版。
 *
 * 接入方只填凭证与参考图；采集、进房、推流、建任务、订阅、渲染全部由
 * `TCloudEffectRealtime` 完成。顺序（先推流、后建流、再订阅）已经收在 SDK 里。
 *
 * ⚠️ SecretKey 只在本机用于签名，不会上传。生产环境请放到业务服务器上算。
 */
@interface ViewController () <UITextFieldDelegate, TCloudEffectResultStreamListener>

@property (nonatomic, strong) UIScrollView *scroll;
@property (nonatomic, strong) UIStackView *contentStack;
@property (nonatomic, strong) UIView *localView;
@property (nonatomic, strong) UIView *remoteView;
@property (nonatomic, strong) UILabel *videoPlaceholder;
@property (nonatomic, strong) UILabel *statePill;
@property (nonatomic, strong) UILabel *roomLabel;
@property (nonatomic, strong) UILabel *statsOverlay;

@property (nonatomic, strong) UITextField *appIdField;
@property (nonatomic, strong) UITextField *secretField;
@property (nonatomic, strong) UITextField *imageField;
@property (nonatomic, strong) UIStackView *configFieldsStack;
@property (nonatomic, strong) UIButton *configToggleBtn;
@property (nonatomic) BOOL configExpanded;

@property (nonatomic, strong) UIButton *startBtn;
@property (nonatomic, strong) UIButton *switchBtn;
@property (nonatomic, strong) UIButton *stopBtn;
@property (nonatomic, strong) UISwitch *externalSwitch;
@property (nonatomic, strong) UISwitch *resultTapSwitch;
@property (nonatomic) NSInteger resultVideoFrames;
@property (nonatomic) NSInteger resultAudioFrames;
@property (nonatomic, strong) NSTimer *externalTimer;
@property (nonatomic, strong) id<TCloudEffectExternalInput> externalInput;
@property (nonatomic) NSInteger externalFrame;

@property (nonatomic, strong) TCloudEffectRealtimeClient *rt;

@property (nonatomic, copy) NSString *roomId;
@property (nonatomic, copy) NSString *anchorId;
@property (nonatomic, copy) NSString *effectUserId;
@property (nonatomic, copy) NSString *imageA;
@property (nonatomic, copy) NSString *imageB;
@property (nonatomic, copy) NSString *currentImage;
@property (nonatomic) TCloudEffectEditingType editingType;
@property (nonatomic) int sdkAppId;
@property (nonatomic, copy) NSString *secretKey;

@end

/* ============================ Localization ============================ */

static NSString *L(NSString *key) {
    static NSDictionary<NSString *, NSString *> *enTable;
    static BOOL prefersChinese;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        prefersChinese = [[[NSLocale preferredLanguages].firstObject lowercaseString] hasPrefix:@"zh"];
        enTable = @{
            @"云特效 Demo": @"Cloud Effect Demo",
            @"实时云特效 · 推流与订阅": @"Real-time cloud effect · publish and subscribe",
            @"连接配置": @"Connection",
            @"展开": @"Expand",
            @"收起": @"Collapse",
            @"SecretKey（仅本地签名用）": @"SecretKey (local signing only)",
            @"参考图公网 URL": @"Reference image public URL",
            @"特效控制": @"Effect",
            @"开始": @"Start",
            @"切换特效": @"Switch effect",
            @"结束": @"End",
            @"推流成功后创建特效任务。":
                @"Create the effect task after publishing.",
            @"外部输入（测试图案）": @"External input (test pattern)",
            @"监听结果流（不自动渲染）": @"Result stream tap (no auto render)",
            @"等待特效画面…": @"Waiting for the effect video…",
            @"正在连接特效…": @"Connecting to the effect…",
            @"本地": @"Local",
            @"特效": @"Effect",
            @"需要摄像头与麦克风权限": @"Camera and microphone permissions are required",
            @"还没有权限": @"Permissions not granted yet",
            @"先填 SDKAppID、SecretKey 与参考图 URL":
                @"Enter SDKAppID, SecretKey and a reference image URL first",
            @"任务还没开播": @"Task is not live yet",
            @"创建失败：参数非法": @"Creation failed: invalid parameters",
            @"已切换：%@": @"Switched: %@",
            @"进房失败 result=%ld": @"Failed to join room result=%ld",
        };
    });
    if (prefersChinese) return key;
    return enTable[key] ?: key;
}

@implementation ViewController

- (void)viewDidLoad {
    [super viewDidLoad];
    self.title = L(@"云特效 Demo");
    self.editingType = TCloudEffectEditingTypeVirtualTryon;
    [self buildUI];
    UITapGestureRecognizer *dismissTap =
        [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(dismissKeyboard)];
    dismissTap.cancelsTouchesInView = NO;
    [self.view addGestureRecognizer:dismissTap];
    [[NSNotificationCenter defaultCenter] addObserver:self
                                             selector:@selector(keyboardWillChangeFrame:)
                                                 name:UIKeyboardWillChangeFrameNotification
                                               object:nil];
    [[NSNotificationCenter defaultCenter] addObserver:self
                                             selector:@selector(keyboardWillChangeFrame:)
                                                 name:UIKeyboardDidShowNotification
                                               object:nil];
    [[NSNotificationCenter defaultCenter] addObserver:self
                                             selector:@selector(keyboardWillHide:)
                                                 name:UIKeyboardWillHideNotification
                                               object:nil];

    // 自动化验证用：外部输入 + 结果流监听，免手点。
    if ([[NSProcessInfo processInfo].arguments containsObject:@"-TCEAutoStart"]) {
        self.externalSwitch.on = YES;
        self.resultTapSwitch.on = YES;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(1.0 * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{
            [self start];
        });
    }
}

- (void)dealloc {
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [self.rt stop];
}

/* ============================ UI ============================ */

static UIColor *TCAColor(uint32_t hex) {
    return [UIColor colorWithRed:((hex >> 16) & 0xFF) / 255.0
                           green:((hex >> 8) & 0xFF) / 255.0
                            blue:(hex & 0xFF) / 255.0
                           alpha:1.0];
}

- (void)buildUI {
    self.view.backgroundColor = TCAColor(0x0E1014);

    self.scroll = [[UIScrollView alloc] init];
    self.scroll.translatesAutoresizingMaskIntoConstraints = NO;
    self.scroll.keyboardDismissMode = UIScrollViewKeyboardDismissModeOnDrag;
    self.scroll.alwaysBounceVertical = YES;
    self.scroll.showsVerticalScrollIndicator = NO;
    [self.view addSubview:self.scroll];

    [NSLayoutConstraint activateConstraints:@[
        [self.scroll.topAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.topAnchor],
        [self.scroll.leadingAnchor constraintEqualToAnchor:self.view.leadingAnchor],
        [self.scroll.trailingAnchor constraintEqualToAnchor:self.view.trailingAnchor],
        [self.scroll.bottomAnchor constraintEqualToAnchor:self.view.bottomAnchor],
    ]];

    self.contentStack = [[UIStackView alloc] init];
    self.contentStack.axis = UILayoutConstraintAxisVertical;
    self.contentStack.spacing = 16;
    self.contentStack.translatesAutoresizingMaskIntoConstraints = NO;
    [self.scroll addSubview:self.contentStack];

    [NSLayoutConstraint activateConstraints:@[
        [self.contentStack.topAnchor constraintEqualToAnchor:self.scroll.contentLayoutGuide.topAnchor
                                                    constant:12],
        [self.contentStack.leadingAnchor constraintEqualToAnchor:self.scroll.frameLayoutGuide.leadingAnchor
                                                        constant:20],
        [self.contentStack.trailingAnchor constraintEqualToAnchor:self.scroll.frameLayoutGuide.trailingAnchor
                                                         constant:-20],
        [self.contentStack.bottomAnchor constraintEqualToAnchor:self.scroll.contentLayoutGuide.bottomAnchor
                                                       constant:-28],
    ]];

    UILabel *title = [self label:L(@"云特效 Demo")
                            font:[UIFont systemFontOfSize:26 weight:UIFontWeightBold]
                           color:TCAColor(0xF5F7FA)];
    UILabel *subtitle = [self label:L(@"实时云特效 · 推流与订阅")
                               font:[UIFont systemFontOfSize:13]
                              color:TCAColor(0x8A93A3)];
    [self.contentStack addArrangedSubview:[self verticalStack:@[title, subtitle] spacing:4]];

    [self.contentStack addArrangedSubview:[self buildVideoCard]];

    self.roomLabel = [self label:@"room: -"
                            font:[UIFont systemFontOfSize:11]
                           color:TCAColor(0x8A93A3)];
    [self.contentStack addArrangedSubview:self.roomLabel];

    [self.contentStack addArrangedSubview:[self buildConfigCard]];
    [self.contentStack addArrangedSubview:[self buildActionCard]];

    [self setButton:self.startBtn enabled:YES];
    [self setButton:self.switchBtn enabled:NO];
    [self setButton:self.stopBtn enabled:NO];
    [self updateOverlay:@"idle"];
}

- (UILabel *)label:(NSString *)text font:(UIFont *)font color:(UIColor *)color {
    UILabel *l = [[UILabel alloc] init];
    l.text = text;
    l.font = font;
    l.textColor = color;
    l.numberOfLines = 0;
    return l;
}

- (UIStackView *)verticalStack:(NSArray<UIView *> *)views spacing:(CGFloat)spacing {
    UIStackView *s = [[UIStackView alloc] initWithArrangedSubviews:views];
    s.axis = UILayoutConstraintAxisVertical;
    s.spacing = spacing;
    return s;
}

- (UIView *)cardView {
    UIView *v = [[UIView alloc] init];
    v.backgroundColor = TCAColor(0x171A21);
    v.layer.cornerRadius = 16;
    v.layoutMargins = UIEdgeInsetsMake(16, 16, 16, 16);
    return v;
}

- (UILabel *)sectionLabel:(NSString *)text {
    return [self label:text
                 font:[UIFont systemFontOfSize:12 weight:UIFontWeightSemibold]
                color:TCAColor(0x8A93A3)];
}

- (UITextField *)textField:(NSString *)placeholder {
    UITextField *f = [[UITextField alloc] init];
    f.translatesAutoresizingMaskIntoConstraints = NO;
    f.backgroundColor = TCAColor(0x22262F);
    f.layer.cornerRadius = 10;
    f.textColor = TCAColor(0xF5F7FA);
    f.font = [UIFont systemFontOfSize:15];
    f.tintColor = TCAColor(0x3DDC97);
    f.delegate = self;
    f.returnKeyType = UIReturnKeyDone;
    f.autocorrectionType = UITextAutocorrectionTypeNo;
    f.autocapitalizationType = UITextAutocapitalizationTypeNone;
    f.clearButtonMode = UITextFieldViewModeWhileEditing;
    f.attributedPlaceholder = [[NSAttributedString alloc]
        initWithString:placeholder
            attributes:@{NSForegroundColorAttributeName: TCAColor(0x6E7787)}];
    UIView *pad = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 14, 1)];
    f.leftView = pad;
    f.leftViewMode = UITextFieldViewModeAlways;
    [f.heightAnchor constraintEqualToConstant:46].active = YES;
    return f;
}

- (UIButton *)primaryButton:(NSString *)title {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    [b setTitle:title forState:UIControlStateNormal];
    [b setTitleColor:TCAColor(0x0B0F0C) forState:UIControlStateNormal];
    b.titleLabel.font = [UIFont systemFontOfSize:16 weight:UIFontWeightSemibold];
    b.backgroundColor = TCAColor(0x3DDC97);
    b.layer.cornerRadius = 12;
    [b.heightAnchor constraintEqualToConstant:48].active = YES;
    return b;
}

- (UIButton *)dangerButton:(NSString *)title {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    [b setTitle:title forState:UIControlStateNormal];
    [b setTitleColor:TCAColor(0xFF7A85) forState:UIControlStateNormal];
    b.titleLabel.font = [UIFont systemFontOfSize:16 weight:UIFontWeightSemibold];
    b.backgroundColor = TCAColor(0x241A1D);
    b.layer.cornerRadius = 12;
    b.layer.borderWidth = 1;
    b.layer.borderColor = TCAColor(0x4A2A31).CGColor;
    [b.heightAnchor constraintEqualToConstant:48].active = YES;
    return b;
}

- (UIButton *)compactButton:(NSString *)title {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    [b setTitle:title forState:UIControlStateNormal];
    [b setTitleColor:TCAColor(0xD7DEE8) forState:UIControlStateNormal];
    b.titleLabel.font = [UIFont systemFontOfSize:15 weight:UIFontWeightMedium];
    b.backgroundColor = TCAColor(0x22262F);
    b.layer.cornerRadius = 10;
    [b.heightAnchor constraintEqualToConstant:42].active = YES;
    return b;
}

- (void)setButton:(UIButton *)button enabled:(BOOL)enabled {
    button.enabled = enabled;
    button.alpha = enabled ? 1.0 : 0.42;
}

- (UIStackView *)headerRow:(NSArray<UIView *> *)views {
    UIStackView *row = [[UIStackView alloc] initWithArrangedSubviews:views];
    row.axis = UILayoutConstraintAxisHorizontal;
    row.alignment = UIStackViewAlignmentCenter;
    row.spacing = 8;
    if (views.count > 0) {
        UIView *last = views.lastObject;
        [last setContentHuggingPriority:UILayoutPriorityRequired
                                forAxis:UILayoutConstraintAxisHorizontal];
    }
    return row;
}

- (UILabel *)videoTag:(NSString *)text color:(UIColor *)color {
    UILabel *tag = [self label:[NSString stringWithFormat:@" %@ ", text]
                         font:[UIFont systemFontOfSize:10 weight:UIFontWeightSemibold]
                        color:color];
    tag.textAlignment = NSTextAlignmentCenter;
    tag.backgroundColor = [UIColor colorWithWhite:0 alpha:0.55];
    tag.layer.cornerRadius = 8;
    tag.clipsToBounds = YES;
    tag.translatesAutoresizingMaskIntoConstraints = NO;
    return tag;
}

- (UIView *)buildVideoCard {
    UIView *card = [[UIView alloc] init];
    card.backgroundColor = TCAColor(0x0A0C10);
    card.layer.cornerRadius = 18;
    card.clipsToBounds = YES;
    [card.heightAnchor constraintEqualToConstant:260].active = YES;

    UIView *localContainer = [[UIView alloc] init];
    localContainer.backgroundColor = TCAColor(0x11151B);
    self.localView = [[UIView alloc] init];
    self.localView.translatesAutoresizingMaskIntoConstraints = NO;
    [localContainer addSubview:self.localView];
    [NSLayoutConstraint activateConstraints:@[
        [self.localView.topAnchor constraintEqualToAnchor:localContainer.topAnchor],
        [self.localView.leadingAnchor constraintEqualToAnchor:localContainer.leadingAnchor],
        [self.localView.trailingAnchor constraintEqualToAnchor:localContainer.trailingAnchor],
        [self.localView.bottomAnchor constraintEqualToAnchor:localContainer.bottomAnchor],
    ]];
    UILabel *localTag = [self videoTag:L(@"本地") color:TCAColor(0xD7DEE8)];
    [localContainer addSubview:localTag];
    [NSLayoutConstraint activateConstraints:@[
        [localTag.leadingAnchor constraintEqualToAnchor:localContainer.leadingAnchor constant:6],
        [localTag.bottomAnchor constraintEqualToAnchor:localContainer.bottomAnchor constant:-6],
        [localTag.heightAnchor constraintEqualToConstant:20],
        [localTag.widthAnchor constraintGreaterThanOrEqualToConstant:44],
    ]];

    UIView *effectContainer = [[UIView alloc] init];
    effectContainer.backgroundColor = TCAColor(0x11151B);
    self.remoteView = [[UIView alloc] init];
    self.remoteView.translatesAutoresizingMaskIntoConstraints = NO;
    [effectContainer addSubview:self.remoteView];
    [NSLayoutConstraint activateConstraints:@[
        [self.remoteView.topAnchor constraintEqualToAnchor:effectContainer.topAnchor],
        [self.remoteView.leadingAnchor constraintEqualToAnchor:effectContainer.leadingAnchor],
        [self.remoteView.trailingAnchor constraintEqualToAnchor:effectContainer.trailingAnchor],
        [self.remoteView.bottomAnchor constraintEqualToAnchor:effectContainer.bottomAnchor],
    ]];

    self.videoPlaceholder = [self label:L(@"等待特效画面…")
                                   font:[UIFont systemFontOfSize:12]
                                  color:TCAColor(0x6E7787)];
    self.videoPlaceholder.textAlignment = NSTextAlignmentCenter;
    self.videoPlaceholder.translatesAutoresizingMaskIntoConstraints = NO;
    [effectContainer addSubview:self.videoPlaceholder];
    [NSLayoutConstraint activateConstraints:@[
        [self.videoPlaceholder.centerXAnchor constraintEqualToAnchor:effectContainer.centerXAnchor],
        [self.videoPlaceholder.centerYAnchor constraintEqualToAnchor:effectContainer.centerYAnchor],
    ]];

    self.statsOverlay = [self label:@"  —  "
                               font:[UIFont systemFontOfSize:10 weight:UIFontWeightSemibold]
                              color:TCAColor(0x3DDC97)];
    self.statsOverlay.textAlignment = NSTextAlignmentCenter;
    self.statsOverlay.numberOfLines = 2;
    self.statsOverlay.backgroundColor = [UIColor colorWithWhite:0 alpha:0.55];
    self.statsOverlay.layer.cornerRadius = 8;
    self.statsOverlay.clipsToBounds = YES;
    self.statsOverlay.translatesAutoresizingMaskIntoConstraints = NO;
    [effectContainer addSubview:self.statsOverlay];
    [NSLayoutConstraint activateConstraints:@[
        [self.statsOverlay.trailingAnchor constraintEqualToAnchor:effectContainer.trailingAnchor constant:-6],
        [self.statsOverlay.topAnchor constraintEqualToAnchor:effectContainer.topAnchor constant:6],
        [self.statsOverlay.widthAnchor constraintGreaterThanOrEqualToConstant:84],
        [self.statsOverlay.heightAnchor constraintGreaterThanOrEqualToConstant:32],
    ]];

    UILabel *effectTag = [self videoTag:L(@"特效") color:TCAColor(0x3DDC97)];
    [effectContainer addSubview:effectTag];
    [NSLayoutConstraint activateConstraints:@[
        [effectTag.leadingAnchor constraintEqualToAnchor:effectContainer.leadingAnchor constant:6],
        [effectTag.bottomAnchor constraintEqualToAnchor:effectContainer.bottomAnchor constant:-6],
        [effectTag.heightAnchor constraintEqualToConstant:20],
        [effectTag.widthAnchor constraintGreaterThanOrEqualToConstant:44],
    ]];

    UIStackView *panes = [[UIStackView alloc] initWithArrangedSubviews:@[localContainer, effectContainer]];
    panes.axis = UILayoutConstraintAxisHorizontal;
    panes.spacing = 8;
    panes.distribution = UIStackViewDistributionFillEqually;
    panes.translatesAutoresizingMaskIntoConstraints = NO;
    [card addSubview:panes];
    [NSLayoutConstraint activateConstraints:@[
        [panes.topAnchor constraintEqualToAnchor:card.topAnchor constant:8],
        [panes.leadingAnchor constraintEqualToAnchor:card.leadingAnchor constant:8],
        [panes.trailingAnchor constraintEqualToAnchor:card.trailingAnchor constant:-8],
        [panes.bottomAnchor constraintEqualToAnchor:card.bottomAnchor constant:-8],
    ]];

    self.statePill = [self label:@" idle "
                            font:[UIFont systemFontOfSize:11 weight:UIFontWeightSemibold]
                           color:TCAColor(0x3DDC97)];
    self.statePill.textAlignment = NSTextAlignmentCenter;
    self.statePill.backgroundColor = [UIColor colorWithWhite:0 alpha:0.55];
    self.statePill.layer.cornerRadius = 13;
    self.statePill.clipsToBounds = YES;
    self.statePill.translatesAutoresizingMaskIntoConstraints = NO;
    [card addSubview:self.statePill];
    [NSLayoutConstraint activateConstraints:@[
        [self.statePill.leadingAnchor constraintEqualToAnchor:card.leadingAnchor constant:16],
        [self.statePill.topAnchor constraintEqualToAnchor:card.topAnchor constant:16],
        [self.statePill.heightAnchor constraintEqualToConstant:26],
        [self.statePill.widthAnchor constraintGreaterThanOrEqualToConstant:64],
    ]];

    return card;
}

- (UIView *)buildConfigCard {
    UIView *card = [self cardView];
    UIStackView *stack = [[UIStackView alloc] init];
    stack.axis = UILayoutConstraintAxisVertical;
    stack.spacing = 10;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    [card addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [stack.topAnchor constraintEqualToAnchor:card.layoutMarginsGuide.topAnchor],
        [stack.leadingAnchor constraintEqualToAnchor:card.layoutMarginsGuide.leadingAnchor],
        [stack.trailingAnchor constraintEqualToAnchor:card.layoutMarginsGuide.trailingAnchor],
        [stack.bottomAnchor constraintEqualToAnchor:card.layoutMarginsGuide.bottomAnchor],
    ]];

    UILabel *section = [self sectionLabel:L(@"连接配置")];
    self.configToggleBtn = [UIButton buttonWithType:UIButtonTypeSystem];
    self.configToggleBtn.titleLabel.font = [UIFont systemFontOfSize:12 weight:UIFontWeightMedium];
    [self.configToggleBtn setTitleColor:TCAColor(0x3DDC97) forState:UIControlStateNormal];
    [self.configToggleBtn addTarget:self action:@selector(toggleConfig)
                  forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:[self headerRow:@[section, self.configToggleBtn]]];

    self.configFieldsStack = [[UIStackView alloc] init];
    self.configFieldsStack.axis = UILayoutConstraintAxisVertical;
    self.configFieldsStack.spacing = 10;
    [stack addArrangedSubview:self.configFieldsStack];

    self.appIdField = [self textField:@"SDKAppID"];
    self.appIdField.keyboardType = UIKeyboardTypeNumberPad;
    [self.configFieldsStack addArrangedSubview:self.appIdField];

    self.secretField = [self textField:L(@"SecretKey（仅本地签名用）")];
    self.secretField.secureTextEntry = YES;
    [self.configFieldsStack addArrangedSubview:self.secretField];

    self.imageField = [self textField:L(@"参考图公网 URL")];
    [self.configFieldsStack addArrangedSubview:self.imageField];

    if (DEMO_APP_ID.length > 0) self.appIdField.text = DEMO_APP_ID;
    if (DEMO_SECRET_KEY.length > 0) self.secretField.text = DEMO_SECRET_KEY;
    if (DEMO_IMAGE_URL.length > 0) self.imageField.text = DEMO_IMAGE_URL;

    self.configExpanded = DEMO_APP_ID.length == 0;
    self.configFieldsStack.hidden = !self.configExpanded;
    [self.configToggleBtn setTitle:(self.configExpanded ? L(@"收起") : L(@"展开"))
                          forState:UIControlStateNormal];

    return card;
}

- (UIView *)buildActionCard {
    UIView *card = [self cardView];
    UIStackView *stack = [[UIStackView alloc] init];
    stack.axis = UILayoutConstraintAxisVertical;
    stack.spacing = 12;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    [card addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [stack.topAnchor constraintEqualToAnchor:card.layoutMarginsGuide.topAnchor],
        [stack.leadingAnchor constraintEqualToAnchor:card.layoutMarginsGuide.leadingAnchor],
        [stack.trailingAnchor constraintEqualToAnchor:card.layoutMarginsGuide.trailingAnchor],
        [stack.bottomAnchor constraintEqualToAnchor:card.layoutMarginsGuide.bottomAnchor],
    ]];

    [stack addArrangedSubview:[self sectionLabel:L(@"特效控制")]];

    UILabel *externalLabel = [self label:L(@"外部输入（测试图案）")
                                    font:[UIFont systemFontOfSize:12]
                                   color:TCAColor(0x6E7787)];
    externalLabel.numberOfLines = 1;
    self.externalSwitch = [[UISwitch alloc] init];
    UIStackView *externalRow = [[UIStackView alloc] initWithArrangedSubviews:@[externalLabel, self.externalSwitch]];
    externalRow.axis = UILayoutConstraintAxisHorizontal;
    externalRow.alignment = UIStackViewAlignmentCenter;
    externalRow.spacing = 8;
    [externalLabel setContentHuggingPriority:UILayoutPriorityDefaultLow
                                     forAxis:UILayoutConstraintAxisHorizontal];
    [stack addArrangedSubview:externalRow];

    UILabel *resultTapLabel = [self label:L(@"监听结果流（不自动渲染）")
                                    font:[UIFont systemFontOfSize:12]
                                   color:TCAColor(0x6E7787)];
    self.resultTapSwitch = [[UISwitch alloc] init];
    UIStackView *resultTapRow = [[UIStackView alloc] initWithArrangedSubviews:@[resultTapLabel, self.resultTapSwitch]];
    resultTapRow.axis = UILayoutConstraintAxisHorizontal;
    resultTapRow.alignment = UIStackViewAlignmentCenter;
    resultTapRow.spacing = 8;
    [resultTapLabel setContentHuggingPriority:UILayoutPriorityDefaultLow
                                      forAxis:UILayoutConstraintAxisHorizontal];
    [stack addArrangedSubview:resultTapRow];

    self.startBtn = [self primaryButton:L(@"开始")];
    self.stopBtn = [self dangerButton:L(@"结束")];
    UIStackView *primaryRow = [[UIStackView alloc] initWithArrangedSubviews:@[self.startBtn, self.stopBtn]];
    primaryRow.axis = UILayoutConstraintAxisHorizontal;
    primaryRow.spacing = 12;
    primaryRow.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:primaryRow];

    UILabel *hint = [self label:L(@"推流成功后创建特效任务。")
                           font:[UIFont systemFontOfSize:11]
                          color:TCAColor(0x6E7787)];
    [stack addArrangedSubview:hint];

    self.switchBtn = [self compactButton:L(@"切换特效")];
    [stack addArrangedSubview:self.switchBtn];

    [self.startBtn addTarget:self action:@selector(start) forControlEvents:UIControlEventTouchUpInside];
    [self.stopBtn addTarget:self action:@selector(stopAll) forControlEvents:UIControlEventTouchUpInside];
    [self.switchBtn addTarget:self action:@selector(switchEffect) forControlEvents:UIControlEventTouchUpInside];

    return card;
}

- (void)toggleConfig {
    self.configExpanded = !self.configExpanded;
    self.configFieldsStack.hidden = !self.configExpanded;
    [self.configToggleBtn setTitle:(self.configExpanded ? L(@"收起") : L(@"展开"))
                          forState:UIControlStateNormal];
}

/* ============================ Start ============================ */

- (void)start {
    if (self.externalSwitch.isOn) {
        [self doStart];
        return;
    }
    __weak typeof(self) weakSelf = self;
    dispatch_group_t group = dispatch_group_create();
    __block BOOL camera = NO;
    __block BOOL mic = NO;
    dispatch_group_enter(group);
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo
                             completionHandler:^(BOOL granted) {
        camera = granted;
        dispatch_group_leave(group);
    }];
    dispatch_group_enter(group);
    [[AVAudioSession sharedInstance] requestRecordPermission:^(BOOL granted) {
        mic = granted;
        dispatch_group_leave(group);
    }];
    dispatch_group_notify(group, dispatch_get_main_queue(), ^{
        __strong typeof(weakSelf) self = weakSelf;
        if (!self) return;
        if (camera && mic) {
            [self doStart];
        } else {
            [self showToast:L(@"需要摄像头与麦克风权限")];
        }
    });
}

- (void)doStart {
    NSString *appIdText = [self.appIdField.text stringByTrimmingCharactersInSet:
                           [NSCharacterSet whitespaceAndNewlineCharacterSet]];
    NSString *secret = [self.secretField.text stringByTrimmingCharactersInSet:
                        [NSCharacterSet whitespaceAndNewlineCharacterSet]];
    NSString *image = [self.imageField.text stringByTrimmingCharactersInSet:
                       [NSCharacterSet whitespaceAndNewlineCharacterSet]];
    if (appIdText.length == 0 || secret.length == 0 || image.length == 0) {
        [self showToast:L(@"先填 SDKAppID、SecretKey 与参考图 URL")];
        return;
    }

    self.sdkAppId = appIdText.intValue;
    self.secretKey = secret;
    self.imageA = image;
    self.imageB = DEMO_IMAGE_URL2.length > 0 ? DEMO_IMAGE_URL2 : image;
    self.currentImage = self.imageA;
    self.editingType = TCloudEffectEditingTypeVirtualTryon;

    self.roomId = [NSString stringWithFormat:@"demo_%ld",
                   (long)([[NSDate date] timeIntervalSince1970] * 1000) % 100000];
    self.anchorId = [@"push_" stringByAppendingString:self.roomId];
    self.effectUserId = [@"ai_" stringByAppendingString:self.roomId];

    [self setButton:self.startBtn enabled:NO];
    [self setButton:self.switchBtn enabled:NO];
    [self setButton:self.stopBtn enabled:YES];
    self.statsOverlay.text = @"  —  ";
    self.videoPlaceholder.text = L(@"等待特效画面…");
    self.videoPlaceholder.hidden = NO;
    [self updateOverlay:@"publishing"];

    TCloudEffectRtcInfo *rtc = [[TCloudEffectRtcInfo alloc] init];
    rtc.appId = [NSString stringWithFormat:@"%d", self.sdkAppId];
    rtc.roomId = self.roomId;
    rtc.anchorId = self.anchorId;
    rtc.effectUserId = self.effectUserId;
    // ⚠️ demo：本地现签。生产环境应由业务服务器签发短有效期签名并缓存。
    NSString *anchorSig = [GenerateTestUserSig genTestUserSigWithSdkAppId:self.sdkAppId
                                                                  userId:self.anchorId
                                                               secretKey:self.secretKey];
    NSString *effectSig = [GenerateTestUserSig genTestUserSigWithSdkAppId:self.sdkAppId
                                                                  userId:self.effectUserId
                                                               secretKey:self.secretKey];
    rtc.userSigProvider = ^NSString *(NSString *userId) {
        return [userId isEqualToString:self.anchorId] ? anchorSig : effectSig;
    };

    TCloudEffectRealtimeOptions *options = [[TCloudEffectRealtimeOptions alloc] init];
    options.rtcInfo = rtc;
    options.imageUrl = self.currentImage;
    options.editingType = self.editingType;
    options.moderationLevel = TCloudEffectModerationLevelStrict;
    options.videoContainer = self.remoteView;   // AI 结果渲染到这里
    options.cameraContainer = self.localView;   // 本地预览

    self.rt = [TCloudEffectRealtime createRealtimeClient:options];
    if (!self.rt) {
        [self log:@"Create failed: invalid parameters"];
        [self showToast:L(@"创建失败：参数非法")];
        [self resetSessionUI];
        [self updateOverlay:@"idle"];
        return;
    }

    __weak typeof(self) weakSelf = self;
    self.rt.onErrorListener = ^(NSString *message, TCloudEffectError *error) {
        __strong typeof(weakSelf) self = weakSelf;
        if (!self) return;
        [self log:[NSString stringWithFormat:@"onError: %@ code=%ld", message, (long)error.code]];
        [self showToast:message];
        // 采集阶段失败留在 Idle，可重试
        if (self.rt.state == TCloudEffectRealtimeStateIdle) {
            [self resetSessionUI];
        }
    };
    self.rt.onStateChangeListener = ^(TCloudEffectRealtimeState state) {
        __strong typeof(weakSelf) self = weakSelf;
        if (!self) return;
        dispatch_async(dispatch_get_main_queue(), ^{
            NSString *name = TCloudEffectRealtimeStateName(state) ?: @"unknown";
            [self log:[NSString stringWithFormat:@"State %@", name]];
            [self updateOverlay:name];
            if (state == TCloudEffectRealtimeStateLive) {
                [self setButton:self.switchBtn enabled:YES];
                [self setButton:self.stopBtn enabled:YES];
                [self setButton:self.startBtn enabled:NO];
                self.videoPlaceholder.hidden = YES;
            } else if (state == TCloudEffectRealtimeStateFailed) {
                [self resetSessionUI];
            } else if (state == TCloudEffectRealtimeStateEnded) {
                [self resetSessionUI];
                [self updateOverlay:@"ended"];
            }
        });
    };
    self.rt.logger = ^(NSString *message) {
        __strong typeof(weakSelf) self = weakSelf;
        if (!self) return;
        [self log:[NSString stringWithFormat:@"[sdk] %@", message]];
    };

    if (self.resultTapSwitch.isOn) {
        self.resultVideoFrames = 0;
        self.resultAudioFrames = 0;
        [self.rt setResultStreamListener:self];
        [self log:@"Result stream tap enabled; videoContainer stays blank by design"];
    }

    [self log:[NSString stringWithFormat:@"Capture + start: room=%@ anchor=%@ external=%d",
               self.roomId, self.anchorId, self.externalSwitch.isOn]];
    if (self.externalSwitch.isOn) {
        TCloudEffectVideoProfile *profile = [[TCloudEffectVideoProfile alloc] initWithWidth:360
                                                                                    height:640
                                                                                 frameRate:24
                                                                                   bitrate:800];
        self.externalInput = [self.rt createExternalInput:profile];
        [self startExternalFrames];
        [self.rt start];
    } else {
        [[self.rt createCameraInput:[[TCloudEffectVideoProfile alloc] initWithWidth:720
                                                                           height:1280
                                                                        frameRate:20
                                                                          bitrate:1800]] start];
    }
}

/* ============================ External test frames ============================ */

- (void)startExternalFrames {
    // ⚠️ 只停旧 timer，不能调 stopExternalFrames：那会把刚创建的 externalInput 一起清掉。
    [self.externalTimer invalidate];
    self.externalTimer = nil;
    self.externalFrame = 0;
    __weak typeof(self) weakSelf = self;
    self.externalTimer = [NSTimer scheduledTimerWithTimeInterval:1.0 / 24.0
                                                        repeats:YES
                                                          block:^(NSTimer *timer) {
        [weakSelf pushExternalFrame];
    }];
}

- (void)pushExternalFrame {
    if (!self.externalInput) return;
    const size_t width = 360;
    const size_t height = 640;
    CVPixelBufferRef buffer = NULL;
    NSDictionary *attrs = @{(id)kCVPixelBufferIOSurfacePropertiesKey: @{}};
    if (CVPixelBufferCreate(kCFAllocatorDefault, width, height,
                            kCVPixelFormatType_420YpCbCr8BiPlanarFullRange,
                            (__bridge CFDictionaryRef)attrs, &buffer) != kCVReturnSuccess) {
        return;
    }
    CVPixelBufferLockBaseAddress(buffer, 0);
    uint8_t *yPlane = CVPixelBufferGetBaseAddressOfPlane(buffer, 0);
    size_t yStride = CVPixelBufferGetBytesPerRowOfPlane(buffer, 0);
    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            size_t bar = (x * 8) / width;
            yPlane[y * yStride + x] = (uint8_t)(40 + bar * 24 + (self.externalFrame / 6) % 16);
        }
    }
    uint8_t *uvPlane = CVPixelBufferGetBaseAddressOfPlane(buffer, 1);
    size_t uvStride = CVPixelBufferGetBytesPerRowOfPlane(buffer, 1);
    for (size_t y = 0; y < height / 2; y++) {
        memset(uvPlane + y * uvStride, 128, width);
    }
    CVPixelBufferUnlockBaseAddress(buffer, 0);

    [self.externalInput pushVideoFrame:buffer timestampMs:0];
    CVPixelBufferRelease(buffer);
    self.externalFrame++;
}

- (void)stopExternalFrames {
    [self.externalTimer invalidate];
    self.externalTimer = nil;
    self.externalInput = nil;
}

/* ============================ Switch / stop ============================ */

- (void)switchEffect {
    if (!self.rt) {
        [self showToast:L(@"任务还没开播")];
        return;
    }
    self.currentImage = [self.currentImage isEqualToString:self.imageA] ? self.imageB : self.imageA;
    self.editingType = self.editingType == TCloudEffectEditingTypeVirtualTryon
        ? TCloudEffectEditingTypeStyleTransfer
        : TCloudEffectEditingTypeVirtualTryon;
    TCloudEffectUpdateResult result = [self.rt updateEffect:self.currentImage
                                               editingType:self.editingType];
    [self log:[NSString stringWithFormat:@"Switch → %@ %@ result=%ld",
               TCloudEffectEditingTypeName(self.editingType), self.currentImage, (long)result]];
    if (result == TCloudEffectUpdateResultNotReady) {
        [self showToast:L(@"任务还没开播")];
    } else if (result == TCloudEffectUpdateResultAccepted) {
        [self showToast:[NSString stringWithFormat:L(@"已切换：%@"),
                          TCloudEffectEditingTypeName(self.editingType)]];
    }
}

- (void)stopAll {
    [self stopExternalFrames];
    if (self.rt) {
        [self.rt stop];
        [self log:@"Stop requested"];
    }
    [self leaveTrtc];
    [self resetSessionUI];
    [self updateOverlay:@"ended"];
}

- (void)leaveTrtc {
    self.videoPlaceholder.text = L(@"等待特效画面…");
    self.videoPlaceholder.hidden = NO;
    self.statsOverlay.text = @"  —  ";
}

- (void)resetSessionUI {
    [self stopExternalFrames];
    [self setButton:self.startBtn enabled:YES];
    [self setButton:self.switchBtn enabled:NO];
    [self setButton:self.stopBtn enabled:NO];
}

/* ============================ Keyboard ============================ */

- (void)dismissKeyboard {
    [self.view endEditing:YES];
}

- (BOOL)textFieldShouldReturn:(UITextField *)textField {
    [textField resignFirstResponder];
    return YES;
}


- (void)keyboardWillChangeFrame:(NSNotification *)note {
    NSDictionary *info = note.userInfo;
    CGRect end = [info[UIKeyboardFrameEndUserInfoKey] CGRectValue];
    CGRect endInView = [self.view convertRect:end fromView:nil];
    CGFloat overlap = MAX(0, CGRectGetMaxY(self.view.bounds) - CGRectGetMinY(endInView));
    [self applyKeyboardInset:overlap];
    NSTimeInterval duration = [info[UIKeyboardAnimationDurationUserInfoKey] doubleValue];
    [UIView animateWithDuration:duration animations:^{
        [self.view layoutIfNeeded];
    }];
    // ⚠️ 等这一拍结束、inset 生效后再滚动；和键盘动画同一拍会算错可滚动距离
    dispatch_async(dispatch_get_main_queue(), ^{
        [self scrollActiveFieldIntoView];
    });
}

- (void)keyboardWillHide:(NSNotification *)note {
    [self applyKeyboardInset:0];
}

- (void)applyKeyboardInset:(CGFloat)bottom {
    // ⚠️ 没有这一步时，键盘弹出后输入框会留在键盘下面，输入的字符看不见
    UIEdgeInsets inset = self.scroll.contentInset;
    inset.bottom = bottom;
    self.scroll.contentInset = inset;
    self.scroll.scrollIndicatorInsets = inset;
}

- (UIView *)firstResponderInView:(UIView *)view {
    if (view.isFirstResponder) return view;
    for (UIView *sub in view.subviews) {
        UIView *found = [self firstResponderInView:sub];
        if (found) return found;
    }
    return nil;
}

- (void)scrollActiveFieldIntoView {
    UIView *first = [self firstResponderInView:self.view];
    if (!first) return;
    [self.scroll layoutIfNeeded];

    CGRect rect = [first convertRect:first.bounds toView:self.scroll];
    CGFloat visibleBottom = self.scroll.bounds.size.height - self.scroll.contentInset.bottom;
    CGFloat delta = CGRectGetMaxY(rect) - visibleBottom + 32;
    if (delta <= 0) return;

    CGFloat maxOffset = MAX(0, self.scroll.contentSize.height
                               + self.scroll.contentInset.bottom
                               - self.scroll.bounds.size.height);
    CGFloat target = MIN(maxOffset, self.scroll.contentOffset.y + delta);
    [self.scroll setContentOffset:CGPointMake(0, target) animated:YES];
}

/* ============================ Helpers ============================ */

- (void)updateOverlay:(NSString *)state {
    self.statePill.text = [NSString stringWithFormat:@" %@ ", state];
    self.roomLabel.text = [NSString stringWithFormat:@"room: %@", self.roomId ?: @"-"];

    UIColor *pillBackground = [UIColor colorWithWhite:0 alpha:0.55];
    UIColor *pillText = TCAColor(0x3DDC97);
    if ([state isEqualToString:@"active"]) {
        pillBackground = TCAColor(0x3DDC97);
        pillText = TCAColor(0x0B0F0C);
    } else if ([state isEqualToString:@"failed"] || [state isEqualToString:@"ended"]) {
        pillBackground = TCAColor(0x2A1E22);
        pillText = TCAColor(0xFF7A85);
    }
    self.statePill.backgroundColor = pillBackground;
    self.statePill.textColor = pillText;
}

- (void)showToast:(NSString *)message {
    dispatch_async(dispatch_get_main_queue(), ^{
        UILabel *toast = [[UILabel alloc] init];
        toast.text = [NSString stringWithFormat:@"  %@  ", message];
        toast.numberOfLines = 0;
        toast.textAlignment = NSTextAlignmentCenter;
        toast.font = [UIFont systemFontOfSize:13 weight:UIFontWeightMedium];
        toast.textColor = TCAColor(0xF5F7FA);
        toast.backgroundColor = TCAColor(0x2A2F3A);
        toast.layer.cornerRadius = 12;
        toast.clipsToBounds = YES;
        toast.alpha = 0;
        toast.translatesAutoresizingMaskIntoConstraints = NO;
        [self.view addSubview:toast];
        [NSLayoutConstraint activateConstraints:@[
            [toast.leadingAnchor constraintGreaterThanOrEqualToAnchor:self.view.leadingAnchor constant:24],
            [toast.trailingAnchor constraintLessThanOrEqualToAnchor:self.view.trailingAnchor constant:-24],
            [toast.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
            [toast.bottomAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.bottomAnchor constant:-24],
        ]];
        [UIView animateWithDuration:0.18 animations:^{ toast.alpha = 1.0; } completion:^(BOOL finished) {
            [UIView animateWithDuration:0.25 delay:2.2 options:0 animations:^{
                toast.alpha = 0.0;
            } completion:^(BOOL finished) {
                [toast removeFromSuperview];
            }];
        }];
    });
}

/** 诊断日志只进 Xcode 控制台，不再显示在界面上。 */
- (void)log:(NSString *)line {
    NSLog(@"[EffectDemo] %@", line);
}


/* ============================ TCloudEffectResultStreamListener ============================ */

- (void)onVideoFrame:(CVPixelBufferRef)pixelBuffer timestampMs:(uint64_t)timestampMs {
    self.resultVideoFrames += 1;
    if (self.resultVideoFrames % 30 == 1) {
        [self log:[NSString stringWithFormat:@"Result video frame #%ld %zux%zu ts=%llu",
                   (long)self.resultVideoFrames,
                   CVPixelBufferGetWidth(pixelBuffer),
                   CVPixelBufferGetHeight(pixelBuffer),
                   timestampMs]];
    }
}

- (void)onAudioFrame:(NSData *)pcmData sampleRate:(int)sampleRate
            channels:(int)channels timestampMs:(uint64_t)timestampMs {
    self.resultAudioFrames += 1;
    if (self.resultAudioFrames % 50 == 1) {
        [self log:[NSString stringWithFormat:@"Result audio frame #%ld %dHz %dch",
                   (long)self.resultAudioFrames, sampleRate, channels]];
    }
}

@end
