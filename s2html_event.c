#include "s2html_event.h"
#include <ctype.h>
#include <string.h>

#define CLR_RESET   "\033[0m"
#define CLR_BLUE    "\033[1;34m"
#define CLR_YELLOW  "\033[1;33m"
#define CLR_GREEN   "\033[1;32m"
#define CLR_CYAN    "\033[1;36m"
#define CLR_MAGENTA "\033[1;35m"

static const char *const keywords[] = {
    "auto","break","case","char","const","continue","default","do","double",
    "else","enum","extern","float","for","goto","if","int","long","register",
    "return","short","signed","sizeof","static","struct","switch","typedef",
    "union","unsigned","void","volatile","while","_Bool","_Complex","_Imaginary",
    "inline","restrict"
};

static int is_keyword(const char *s)
{
    size_t i;
    for (i = 0; i < sizeof(keywords) / sizeof(keywords[0]); ++i) {
        if (strcmp(s, keywords[i]) == 0) return 1;
    }
    return 0;
}

static void put(S2Event *e, int c)
{
    size_t n = strlen(e->text);
    if (n + 1 < sizeof(e->text)) {
        e->text[n] = (char)c;
        e->text[n + 1] = '\0';
    }
    if (c == '\n') e->next_line++;
}

static int get(FILE *in, S2Event *e)
{
    int c = fgetc(in);
    if (c == '\n') e->next_line++;
    return c;
}

static void unget(FILE *in, S2Event *e, int c)
{
    if (c == EOF) return;
    if (c == '\n') e->next_line--;
    ungetc(c, in);
}

int s2_next_event(FILE *in, int first, int line, S2Event *e)
{
    int c, quote, escaped = 0;
    memset(e, 0, sizeof(*e));
    e->start_line = line;
    e->next_line = line;

    if (first == '#') {
        e->type = S2_PREPROCESS_DIR;
        put(e, first);
        while ((c = get(in, e)) != EOF && isspace((unsigned char)c) && c != '\n') put(e, c);
        if (c != EOF && c != '\n') {
            if (isalpha((unsigned char)c)) {
                while ((c = get(in, e)) != EOF && (isalnum((unsigned char)c) || c == '_')) put(e, c);
                unget(in, e, c);
            } else {
                unget(in, e, c);
            }
        } else if (c == '\n') {
            unget(in, e, c);
        }
#ifdef DEBUG
        printf(CLR_MAGENTA ";PREPROCESSOR DIRECTIVE begin//\n%s\n;PREPROCESSOR DIRECTIVE ends//" CLR_RESET "\n", e->text);
#endif
        return 0;
    }

    if (first == '<' || first == '"') {
        int peek = fgetc(in);
        if (peek != EOF) ungetc(peek, in);
        if (first == '<' && (isalpha((unsigned char)peek) || peek == '.' || peek == '/')) {
            e->type = S2_HEADER_FILE;
            put(e, first);
            while ((c = get(in, e)) != EOF && c != '>' && c != '\n') put(e, c);
            if (c == '>') put(e, c);
            else if (c != EOF) unget(in, e, c);
            return 0;
        }
    }

    if (isalpha((unsigned char)first) || first == '_') {
        char buf[S2_EVENT_CAPACITY];
        size_t idx = 0;
        buf[idx++] = (char)first;
        while ((c = get(in, e)) != EOF && (isalnum((unsigned char)c) || c == '_')) {
            if (idx + 1 < sizeof(buf)) buf[idx++] = (char)c;
        }
        buf[idx] = '\0';
        unget(in, e, c);

        strcpy(e->text, buf);
        if (is_keyword(buf)) {
            e->type = S2_RESERVED_KEY;
#ifdef DEBUG
            printf(CLR_BLUE ";reserved key word begin//\n%s\n;reserved key word ends//" CLR_RESET "\n", e->text);
#endif
        } else {
            e->type = S2_TEXT;
        }
        return 0;
    }

    if (isdigit((unsigned char)first)) {
        e->type = S2_NUMERIC_CONSTANT;
        put(e, first);
        while ((c = get(in, e)) != EOF &&
               (isalnum((unsigned char)c) || c == '.' || c == '_' || c == '+' || c == '-')) {
            if ((c == '+' || c == '-') &&
                e->text[strlen(e->text) - 1] != 'e' && e->text[strlen(e->text) - 1] != 'E') {
                break;
            }
            put(e, c);
        }
        unget(in, e, c);
#ifdef DEBUG
        printf(CLR_YELLOW ";numeric constant begin//\n%s\n;numeric constant ends//" CLR_RESET "\n", e->text);
#endif
        return 0;
    }

    if (first == '"' || first == '\'') {
        quote = first;
        e->type = (quote == '"') ? S2_STRING : S2_CHARACTER;
        put(e, first);
        while ((c = get(in, e)) != EOF) {
            put(e, c);
            if (escaped) escaped = 0;
            else if (c == '\\') escaped = 1;
            else if (c == quote) break;
            else if (c == '\n') break;
        }
        return 0;
    }

    if (first == '/') {
        c = get(in, e);
        if (c == '/') {
            e->type = S2_COMMENT;
            put(e, first);
            put(e, c);
            while ((c = get(in, e)) != EOF && c != '\n') put(e, c);
            unget(in, e, c);
#ifdef DEBUG
            printf(CLR_GREEN "Single line comment Begin :\n%s\nSingle line comment end" CLR_RESET "\n", e->text);
#endif
            return 0;
        }
        if (c == '*') {
            int prev = 0;
            e->type = S2_COMMENT;
            put(e, first);
            put(e, c);
#ifdef DEBUG
            printf(CLR_CYAN "Multi line comment Begin :\n");
#endif
            while ((c = get(in, e)) != EOF) {
                put(e, c);
#ifdef DEBUG
                putchar(c);
#endif
                if (prev == '*' && c == '/') break;
                prev = c;
            }
#ifdef DEBUG
            printf("\nMulti line comment end :" CLR_RESET "\n");
#endif
            return 0;
        }
        unget(in, e, c);
        e->type = S2_TEXT;
        put(e, first);
        return 0;
    }

    e->type = S2_TEXT;
    put(e, first);
    return 0;
}

static int escaped_write(FILE *out, const char *s)
{
    for (; *s; ++s) {
        switch (*s) {
            case '&': if (fputs("&amp;", out) == EOF) return -1; break;
            case '<': if (fputs("&lt;", out) == EOF) return -1; break;
            case '>': if (fputs("&gt;", out) == EOF) return -1; break;
            case '"': if (fputs("&quot;", out) == EOF) return -1; break;
            default: if (fputc((unsigned char)*s, out) == EOF) return -1;
        }
    }
    return 0;
}

int s2_write_event(FILE *out, const S2Event *e)
{
    const char *class_name = NULL;
    switch (e->type) {
        case S2_RESERVED_KEY:    class_name = "reserved_key"; break;
        case S2_NUMERIC_CONSTANT:class_name = "numeric_constant"; break;
        case S2_STRING:          class_name = "string"; break;
        case S2_CHARACTER:       class_name = "string"; break;
        case S2_COMMENT:         class_name = "comment"; break;
        case S2_PREPROCESS_DIR:  class_name = "preprocess_dir"; break;
        case S2_HEADER_FILE:     class_name = "header_file"; break;
        case S2_TEXT: default:   break;
    }
    if (class_name && fprintf(out, "<span class=\"%s\">", class_name) < 0) return -1;
    if (escaped_write(out, e->text) != 0) return -1;
    if (class_name && fputs("</span>", out) == EOF) return -1;
    return 0;
}
