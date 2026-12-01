#include "trie.h"
#include "klog.h"

#include <string.h>

static uint64_t read_uleb(const uint8_t *p, size_t size, size_t *pos)
{
    uint64_t v = 0;
    int sh = 0;
    while (*pos < size) {
        uint8_t b = p[(*pos)++];
        v |= (uint64_t)(b & 0x7f) << sh;
        if (!(b & 0x80)) {
            break;
        }
        sh += 7;
        if (sh > 63) {
            break;
        }
    }
    return v;
}

uint64_t trie_lookup(const uint8_t *blob, size_t size, const char *sym)
{
    size_t pos = 0;
    size_t depth = 0;
    size_t name_len = strlen(sym);
    size_t consumed = 0;

    while (pos < size && depth++ < 64) {
        uint64_t term = read_uleb(blob, size, &pos);
        if (term) {
            if (consumed == name_len) {
                /* 命中：跳过 flags，读地址 */
                if (pos < size) {
                    uint64_t flags = read_uleb(blob, size, &pos);
                    uint64_t addr = read_uleb(blob, size, &pos);
                    if ((flags & 0x8) != 0) {
                        /* 绝对导出，直接返回 */
                        return addr;
                    }
                    return addr;
                }
                return 0;
            }
            pos += (size_t)term;
        }
        if (pos >= size) {
            return 0;
        }
        uint8_t nchild = blob[pos++];
        uint64_t next = 0;
        for (uint8_t i = 0; i < nchild; i++) {
            size_t e = pos;
            while (e < size && blob[e]) {
                e++;
            }
            if (e >= size) {
                return 0;
            }
            size_t edge_len = e - pos;
            const uint8_t *edge = blob + pos;
            pos = e + 1;
            uint64_t child = read_uleb(blob, size, &pos);

            if (consumed + edge_len <= name_len &&
                memcmp(sym + consumed, edge, edge_len) == 0) {
                consumed += edge_len;
                next = child;
                break;
            }
        }
        if (!next) {
            return 0;
        }
        pos = (size_t)next;
    }
    return 0;
}