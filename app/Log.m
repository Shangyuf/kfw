#import "App.h"

@implementation LogVC

- (void)viewDidLoad
{
    [super viewDidLoad];
    self.title = @"日志";
    self.view.backgroundColor = [UIColor blackColor];

    UITextView *tv = [[UITextView alloc] initWithFrame:self.view.bounds];
    tv.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    tv.editable = NO;
    tv.backgroundColor = [UIColor blackColor];
    tv.tag = 999;
    [self.view addSubview:tv];

    UILabel *top = [[UILabel alloc] initWithFrame:CGRectMake(12, 8, self.view.bounds.size.width - 24, 30)];
    top.text = @"[免责声明] 自由选择使用权，风险自担";
    top.font = [UIFont systemFontOfSize:11];
    top.textColor = [UIColor systemBlueColor];
    top.tag = 998;
    [self.view addSubview:top];

    tv.contentInset = UIEdgeInsetsMake(40, 0, 0, 0);
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(refresh)
                                                 name:@"LogUpdated" object:nil];

    self.navigationItem.rightBarButtonItem =
        [[UIBarButtonItem alloc] initWithTitle:@"清空"
                                         style:UIBarButtonItemStylePlain
                                        target:self action:@selector(clear)];
}

- (void)refresh
{
    UITextView *tv = [self.view viewWithTag:999];
    NSMutableAttributedString *all = [NSMutableAttributedString new];
    for (NSAttributedString *l in [[LogStore shared] lines]) {
        [all appendAttributedString:l];
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        tv.attributedText = all;
        if (all.length) {
            [tv scrollRangeToVisible:NSMakeRange(all.length - 1, 1)];
        }
    });
}

- (void)clear
{
    [[LogStore shared] clear];
    [self refresh];
}

@end