#ifndef PARSER_H
#define PARSER_H

#include <stdbool.h>

#define MAX_HEADER_NAME_LEN 64
#define MAX_HEADER_VALUE_LEN 1024

typedef struct {
    char name[MAX_HEADER_NAME_LEN];
    char value[MAX_HEADER_VALUE_LEN];
} header_t;

int parse_headers(const char *start, header_t *headers, int max_headers, int *headers_end_pos);
const char *find_header(header_t *headers, int count, const char *name);

#endif // PARSER_H