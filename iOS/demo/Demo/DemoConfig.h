//
//  测试配置（编译期）。
//
//  复制 `DemoConfig.local.h.example` 为 `DemoConfig.local.h`（gitignore），填值后重新编译。
//  ⚠️ 仅测试包：SecretKey 会被编进二进制。
//

#ifndef DemoConfig_h
#define DemoConfig_h

#if __has_include("DemoConfig.local.h")
#import "DemoConfig.local.h"
#endif

#ifndef DEMO_APP_ID
#define DEMO_APP_ID @""
#endif

#ifndef DEMO_SECRET_KEY
#define DEMO_SECRET_KEY @""
#endif

#ifndef DEMO_IMAGE_URL
#define DEMO_IMAGE_URL @""
#endif

#ifndef DEMO_IMAGE_URL2
#define DEMO_IMAGE_URL2 @""
#endif

#endif /* DemoConfig_h */
