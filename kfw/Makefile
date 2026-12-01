# kfw —— 未越狱 iOS 内核读写 + 跨进程读写框架
#
# 交叉编译：需要 Xcode 的 iphoneos SDK
#   make            -> kfw.dylib
#   make static     -> kfw.a（链进主二进制，导出五个 ABI 符号）
#   make clean

APP      := kfw
SDK      ?= $(shell xcrun --sdk iphoneos --show-sdk-path)
CC       := xcrun -sdk iphoneos clang
ARCH     := arm64
MINIOS   := 15.0

CFLAGS   := -arch $(ARCH) -isysroot $(SDK) -miphoneos-version-min=$(MINIOS) \
            -O2 -g -fPIC -fvisibility=hidden -Wall -Wextra -Wno-unused-parameter \
            -Iinclude -D__IOS__

LDFLAGS_DYLIB := -arch $(ARCH) -isysroot $(SDK) -miphoneos-version-min=$(MINIOS) \
                 -dynamiclib -install_name @executable_path/Frameworks/$(APP).dylib \
                 -framework Foundation -framework IOKit

SRC      := $(wildcard src/*.c)
OBJ      := $(SRC:.c=.o)

.PHONY: all static clean

all: $(APP).dylib

$(APP).dylib: $(OBJ)
	$(CC) $(LDFLAGS_DYLIB) -o $@ $(OBJ)
	@echo "built $@"

static: $(OBJ)
	libtool -static -o $(APP).a $(OBJ)
	@echo "built $(APP).a"

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJ) $(APP).dylib $(APP).a