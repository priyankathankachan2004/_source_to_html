#ifndef S2HTML_EVENT_H
#define S2HTML_EVENT_H

#include <stdio.h>
#include <stddef.h>

#define S2_EVENT_CAPACITY 8192

typedef enum {
    S2_TEXT,
    S2_RESERVED_KEY,
    S2_NUMERIC_CONSTANT,
    S2_STRING,
    S2_CHARACTER,
    S2_COMMENT,
    S2_PREPROCESS_DIR,
    S2_HEADER_FILE
} S2TokenType;

typedef struct {
    S2TokenType type;
    char text[S2_EVENT_CAPACITY];
    int start_line;
    int next_line;
} S2Event;

int s2_next_event(FILE *input, int first_char, int line, S2Event *event);
int s2_write_event(FILE *output, const S2Event *event);

#endif
