#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include "parser.h"

int parse_headers(const char *start, header_t *headers, int max_headers, int *headers_end_pos) {
    if (!start || !headers || max_headers <= 0 || !headers_end_pos) {
        printf("Bad input to parser\n");
        return -1;
    }

    const char *current = start;
    int count = 0;
    int total_offset = 0;

    while (count < max_headers) {
        if (strncmp(current, "\r\n\r\n", 4) == 0) {
            *headers_end_pos = total_offset + 4;
            return count;
        }

        // Look for end of line: prefer \r\n, fall back to \n
        const char *line_end = strstr(current, "\r\n");
        if (line_end) {
            line_end += 2; // include \r\n
        } else {
            line_end = strchr(current, '\n');
            if (line_end) {
                line_end += 1; // include \n
            } else {
                // No complete line found — incomplete input
                printf("Not full header\n");
                return -1;
            }
        }

        size_t line_len = line_end - current;

        // Check if this line is empty (after skipping possible \r\n or \n)
        bool is_empty_line = false;
        if (line_len == 2 && memcmp(current, "\r\n", 2) == 0) {
            is_empty_line = true;
        } else if (line_len == 1 && *current == '\n') {
            is_empty_line = true;
        }

        if (is_empty_line) {
            *headers_end_pos = total_offset + line_len;
            return count;
        }

        // Handle folded headers (line starts with space or tab)
        if (count > 0 && (*current == ' ' || *current == '\t')) {
            // Fold into previous header
            const char *trimmed = current;
            size_t leading_ws = 0;
            while (leading_ws < line_len && (trimmed[leading_ws] == ' ' || trimmed[leading_ws] == '\t')) {
                leading_ws++;
            }
            const char *content = trimmed + leading_ws;
            size_t content_len = line_len - leading_ws;

            // Remove trailing \r\n or \n from content_len if present
            if (content_len > 0 && content[content_len - 1] == '\n') {
                content_len--;
                if (content_len > 0 && content[content_len - 1] == '\r') {
                    content_len--;
                }
            }

            if (content_len > 0) {
                char *prev_val = headers[count - 1].value;
                size_t existing_len = strlen(prev_val);
                if (existing_len + 1 + content_len < MAX_HEADER_VALUE_LEN) {
                    strcat(prev_val, " ");
                    strncat(prev_val, content, content_len);
                    prev_val[existing_len + 1 + content_len] = '\0';
                }
            }
        } else {
            // Parse new header: find ':'
            const char *colon = memchr(current, ':', line_len);
            if (!colon || colon == current) {
                printf("Bad header format\n");
                return -1;
            }

            size_t name_len = colon - current;
            if (name_len >= MAX_HEADER_NAME_LEN) {
                printf("Header name too long\n");
                return -1;
            }

            strncpy(headers[count].name, current, name_len);
            headers[count].name[name_len] = '\0';

            // Skip colon and whitespace
            const char *value_start = colon + 1;
            while (value_start < line_end && (*value_start == ' ' || *value_start == '\t')) {
                value_start++;
            }

            size_t value_len = line_end - value_start;
            if (value_len > 0 && value_start[value_len - 1] == '\n') {
                value_len--;
                if (value_len > 0 && value_start[value_len - 1] == '\r') {
                    value_len--;
                }
            }

            if (value_len >= MAX_HEADER_VALUE_LEN) {
                printf("Header value too long\n");
                return -1;
            }

            if (value_len > 0) {
                strncpy(headers[count].value, value_start, value_len);
                headers[count].value[value_len] = '\0';
            } else {
                headers[count].value[0] = '\0';
            }

            count++;
        }

        total_offset += line_len;
        current = line_end;
    }

    // Too many headers
    printf("Too many headers\n");
    return -1;
}

const char *find_header(header_t *headers, int count, const char *name) {
    if (!headers || !name) return NULL;
    for (int i = 0; i < count; i++) {
        if (!strncmp(headers[i].name, name, MAX_HEADER_NAME_LEN)) {
            return headers[i].value;
        }
    }
    return NULL;
}