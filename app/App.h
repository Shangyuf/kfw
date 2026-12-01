#import <UIKit/UIKit.h>

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@property (nonatomic, strong) UIWindow *window;
@end

@interface LogStore : NSObject
+ (instancetype)shared;
- (void)append:(NSString *)line level:(int)level;
- (NSArray<NSAttributedString *> *)lines;
- (void)clear;
@end

@interface RootVC : UITabBarController
@end

@interface SettingsVC : UITableViewController
@end

@interface LogVC : UIViewController
@end

void app_log(NSString *fmt, ...);