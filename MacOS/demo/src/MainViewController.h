#pragma once

#import <Cocoa/Cocoa.h>

#import "TrtcManager.h"

@interface MainViewController : NSViewController <TrtcManagerDelegate>
/** Stops the effect task and TRTC; safe to call more than once. */
- (void)shutdown;
/** Path of the demo.ini currently in use (may be nil). */
- (NSString*)configPath;
@end
