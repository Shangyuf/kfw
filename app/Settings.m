#import "App.h"
#import <dispatch/dispatch.h>

int  kfw_start(void);
int  kfw_start_state(void);
bool kfw_ready(void);
const char *kfw_last_error(void);

bool priv_root(void);
bool priv_unsandbox(void);
bool priv_task_for_pid(void);

bool rcall_inject(const char *path);
uint64_t game_task(void);
void physrw_end(void);

NSString *const kGameName = @"CounterFlame";
NSString *const kDylibPath = @"/var/tmp/cf_probe3_ar.dylib";

typedef NS_ENUM(NSInteger, RowKind) {
    RowKeepAlive, RowGetRoot, RowClearRoot, RowInject, RowUninject, RowLogout
};

@implementation SettingsVC {
    UISwitch *_keep;
    UILabel *_stat;
    BOOL _rooted, _injected;
    UIBackgroundTaskIdentifier _bg;
}

- (instancetype)init
{
    return [super initWithStyle:UITableViewStyleInsetGrouped];
}

- (void)viewDidLoad
{
    [super viewDidLoad];
    self.title = @"设置";
    self.tableView.backgroundColor = [UIColor blackColor];

    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(onLog)
                                                 name:@"LogUpdated" object:nil];
}

- (void)onLog
{
    NSArray *l = [[LogStore shared] lines];
    if (l.count) {
        dispatch_async(dispatch_get_main_queue(), ^{
            NSAttributedString *last = l.lastObject;
            self->_stat.attributedText = last;
        });
    }
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tv { return 4; }

- (NSInteger)tableView:(UITableView *)tv numberOfRowsInSection:(NSInteger)s
{
    if (s == 0) return 1;
    if (s == 1) return 2;
    if (s == 2) return 2;
    return 1;
}

- (NSString *)tableView:(UITableView *)tv titleForHeaderInSection:(NSInteger)s
{
    switch (s) {
        case 0: return @"进程守护";
        case 1: return @"权限管理";
        case 2: return @"辅助功能";
        default: return @"设备管理";
    }
}

- (UITableViewCell *)tableView:(UITableView *)tv cellForRowAtIndexPath:(NSIndexPath *)ip
{
    UITableViewCell *c = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleValue1
                                                reuseIdentifier:nil];
    c.backgroundColor = [UIColor colorWithWhite:0.09 alpha:1];
    c.textLabel.textColor = [UIColor whiteColor];
    c.selectionStyle = UITableViewCellSelectionStyleNone;

    if (ip.section == 0) {
        c.textLabel.text = @"进程守护";
        _keep = [UISwitch new];
        _keep.on = YES;
        [_keep addTarget:self action:@selector(onKeep:) forControlEvents:UIControlEventValueChanged];
        c.accessoryView = _keep;
    } else if (ip.section == 1) {
        if (ip.row == 0) {
            c.textLabel.text = @"获取 ROOT";
            c.textLabel.textColor = [UIColor systemBlueColor];
        } else {
            c.textLabel.text = @"清理 ROOT";
            c.textLabel.textColor = _rooted ? [UIColor systemBlueColor] : [UIColor grayColor];
        }
    } else if (ip.section == 2) {
        if (ip.row == 0) {
            c.textLabel.text = _injected ? @"卸载注入" : @"注入游戏";
            c.textLabel.textColor = [UIColor systemBlueColor];
        } else {
            c.textLabel.text = @"状态";
            _stat = c.detailTextLabel;
            _stat.textColor = [UIColor lightGrayColor];
            _stat.text = kfw_ready() ? @"就绪" : @"未获取内核";
        }
    } else {
        c.textLabel.text = @"注销设备";
        c.textLabel.textColor = [UIColor systemOrangeColor];
    }
    return c;
}

- (void)tableView:(UITableView *)tv didSelectRowAtIndexPath:(NSIndexPath *)ip
{
    [tv deselectRowAtIndexPath:ip animated:YES];

    if (ip.section == 1 && ip.row == 0) {
        app_log(@"[*] 开始获取内核");
        dispatch_async(dispatch_get_global_queue(0, 0), ^{
            int rc = kfw_start();
            if (rc == -101) {
                app_log(@"[*] 内核利用正在运行，别重复点");
            } else if (rc == 0 && priv_task_for_pid()) {
                self->_rooted = YES;
                app_log(@"[+] 获取成功");
            } else {
                app_log(@"[!] 失败：%s", kfw_last_error());
            }
            dispatch_async(dispatch_get_main_queue(), ^{ [self.tableView reloadData]; });
        });
    } else if (ip.section == 1 && ip.row == 1) {
        dispatch_async(dispatch_get_global_queue(0, 0), ^{
            physrw_end();
            self->_rooted = NO;
            app_log(@"[*] ROOT 已清理");
            dispatch_async(dispatch_get_main_queue(), ^{ [self.tableView reloadData]; });
        });
    } else if (ip.section == 2 && ip.row == 0) {
        if (!kfw_ready()) {
            app_log(@"[!] 内核未就绪");
            return;
        }
        if (_injected) {
            _injected = NO;
            app_log(@"[*] 已卸载，重开游戏生效");
            [self.tableView reloadData];
            return;
        }
        __weak SettingsVC *weakSelf = self;
        dispatch_async(dispatch_get_global_queue(0, 0), ^{
            [NSThread sleepForTimeInterval:1.0];
            BOOL ok = game_task() && rcall_inject(kDylibPath.UTF8String);
            dispatch_async(dispatch_get_main_queue(), ^{
                SettingsVC *self2 = weakSelf;
                if (!self2) {
                    return;
                }
                self2->_injected = ok;
                app_log(ok ? @"[+] 注入完成" : @"[!] 注入失败");
                [self2.tableView reloadData];
            });
        });
    } else if (ip.section == 3) {
        UIAlertController *a = [UIAlertController alertControllerWithTitle:@"注销设备"
                            message:@"执行注销会自动清理 ROOT 环境，确保系统处于干净状态"
                     preferredStyle:UIAlertControllerStyleAlert];
        [a addAction:[UIAlertAction actionWithTitle:@"确定" style:UIAlertActionStyleDestructive
                                            handler:^(UIAlertAction *x) {
            dispatch_async(dispatch_get_global_queue(0, 0), ^{ physrw_end(); });
            self->_rooted = NO;
            self->_injected = NO;
            app_log(@"[*] 已注销");
            dispatch_async(dispatch_get_main_queue(), ^{ [self.tableView reloadData]; });
        }]];
        [a addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel handler:nil]];
        [self presentViewController:a animated:YES completion:nil];
    }
}

- (void)onKeep:(UISwitch *)s
{
    if (s.on) {
        _bg = [[UIApplication sharedApplication] beginBackgroundTaskWithExpirationHandler:^{}];
    } else if (_bg) {
        [[UIApplication sharedApplication] endBackgroundTask:_bg];
        _bg = UIBackgroundTaskInvalid;
    }
}

@end