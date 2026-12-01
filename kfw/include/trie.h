#ifndef TRIE_H
#define TRIE_H

#include <stdint.h>
#include <stddef.h>

/* 在导出表里查符号，返回相对基址的偏移；0 表示未找到 */
uint64_t trie_lookup(const uint8_t *blob, size_t size, const char *sym);

#endif /* TRIE_H */