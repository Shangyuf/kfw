#import "App.h"

@implementation RootVC

- (void)viewDidLoad
{
    [super viewDidLoad];
    SettingsVC *s = [SettingsVC new];
    LogVC *l = [LogVC new];

    UINavigationController *n1 = [[UINavigationController alloc] initWithRootViewController:s];
    UINavigationController *n2 = [[UINavigationController alloc] initWithRootViewController:l];

    n1.tabBarItem = [[UITabBarItem alloc] initWithTitle:@"设置"
                                                  image:[UIImage systemImageNamed:@"gearshape"]
                                                    tag:0];
    n2.tabBarItem = [[UITabBarItem alloc] initWithTitle:@"日志"
                                                  image:[UIImage systemImageNamed:@"terminal"]
                                                    tag:1];
    self.viewControllers = @[ n1, n2 ];
    self.tabBar.backgroundColor = [UIColor colorWithWhite:0.08 alpha:1];
}

@end

@implementation AppDelegate

- (BOOL)application:(UIApplication *)app didFinishLaunchingWithOptions:(NSDictionary *)o
{
    self.window = [[UIWindow alloc] initWithFrame:[UIScreen mainScreen].bounds];
    self.window.rootViewController = [RootVC new];
    [self.window makeKeyAndVisible];
    app_log(@"[*] 应用启动");
    return YES;
}

@end
