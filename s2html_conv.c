#include "s2html_conv.h"
#include "s2html_event.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int write_html_header(FILE *out)
{
    return fprintf(out,
        "<!DOCTYPE html>\n"
        "<html lang=\"en-US\">\n"
        "<head>\n"
        "<title>s2html</title>\n"
        "<meta charset=\"UTF-8\">\n"
        "<link rel=\"stylesheet\" href=\"styles.css\">\n"
        "<style>body {background-color : lightgrey;}</style>\n"
        "</head>\n"
        "<body>\n"
        "<pre>\n") < 0 ? -1 : 0;
}

int s2html_convert_file(const char *input_path, const char *output_path)
{
    FILE *in = NULL, *out = NULL;
    int ch, line = 1, result = 0;

    in = fopen(input_path, "rb");
    if (!in) {
        perror(input_path);
        return -1;
    }
    out = fopen(output_path, "wb");
    if (!out) {
        perror(output_path);
        fclose(in);
        return -1;
    }

    if (write_html_header(out) != 0) result = -1;

    while (result == 0 && (ch = fgetc(in)) != EOF) {
        S2Event event;
        if (s2_next_event(in, ch, line, &event) != 0) {
            result = -1;
            break;
        }
        if (s2_write_event(out, &event) != 0) {
            result = -1;
            break;
        }
        line = event.next_line;
    }

    if (result == 0 && fprintf(out, "\n</pre>\n</body>\n</html>\n") < 0) result = -1;

    if (ferror(in)) result = -1;
    if (fclose(in) != 0) result = -1;
    if (fclose(out) != 0) result = -1;

    if (result == 0) {
        printf("output file %s generated\n", output_path);
    }
    return result;
}
