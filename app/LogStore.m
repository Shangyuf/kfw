#import "App.h"
#import <pthread.h>

@implementation LogStore {
    NSMutableArray<NSAttributedString *> *_buf;
    pthread_mutex_t _mtx;
}

+ (instancetype)shared
{
    static LogStore *s;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ s = [LogStore new]; });
    return s;
}

- (instancetype)init
{
    if ((self = [super init])) {
        _buf = [NSMutableArray array];
        pthread_mutex_init(&_mtx, NULL);
    }
    return self;
}

- (void)append:(NSString *)line level:(int)level
{
    UIColor *c = [UIColor systemBlueColor];
    if (level == 1) c = [UIColor systemRedColor];
    if (level == 2) c = [UIColor systemGreenColor];

    NSDictionary *attr = @{ NSForegroundColorAttributeName: c,
                            NSFontAttributeName: [UIFont monospacedSystemFontOfSize:11 weight:UIFontWeightRegular] };
    NSAttributedString *as = [[NSAttributedString alloc] initWithString:
        [line stringByAppendingString:@"\n"] attributes:attr];

    pthread_mutex_lock(&_mtx);
    [_buf addObject:as];
    if (_buf.count > 2000) {
        [_buf removeObjectAtIndex:0];
    }
    pthread_mutex_unlock(&_mtx);

    [[NSNotificationCenter defaultCenter] postNotificationName:@"LogUpdated" object:nil];
}

- (NSArray<NSAttributedString *> *)lines
{
    pthread_mutex_lock(&_mtx);
    NSArray *copy = [_buf copy];
    pthread_mutex_unlock(&_mtx);
    return copy;
}

- (void)clear
{
    pthread_mutex_lock(&_mtx);
    [_buf removeAllObjects];
    pthread_mutex_unlock(&_mtx);
}

@end

void app_log(NSString *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    NSString *s = [[NSString alloc] initWithFormat:fmt arguments:ap];
    va_end(ap);

    int level = 0;
    if ([s hasPrefix:@"[!"]) level = 1;
    if ([s hasPrefix:@"[+"]) level = 2;
    [[LogStore shared] append:s level:level];
    NSLog(@"[kfw] %@", s);
}