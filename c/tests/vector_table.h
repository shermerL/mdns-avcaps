#ifndef MDNS_AVCAPS_TEST_VECTOR_TABLE_H
#define MDNS_AVCAPS_TEST_VECTOR_TABLE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Read the same fixtures as the other implementations, including empty fields. */
static const char *file_name;
static size_t line_number;

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%zu: %s\n", file_name, line_number, #expr); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void run_table(const char *path, const char *header, size_t columns,
                      size_t rows, void (*check_row)(char **))
{
    char line[512], names[64][64], *fields[7];
    size_t count = 0;
    file_name = path;
    line_number = 0;
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL);
    CHECK(rows <= 64 && columns <= 7);
    while (fgets(line, sizeof line, file)) {
        ++line_number;
        size_t end = strcspn(line, "\r\n");
        CHECK(strcmp(line + end, "\n") == 0 || strcmp(line + end, "\r\n") == 0);
        line[end] = '\0';
        if (line_number == 1) {
            CHECK(strcmp(line, header) == 0);
            continue;
        }

        CHECK(count < rows);
        fields[0] = line;
        for (size_t i = 1; i < columns; ++i) {
            char *tab = strchr(fields[i - 1], '\t');
            CHECK(tab != NULL);
            *tab = '\0';
            fields[i] = tab + 1;
        }
        CHECK(strchr(fields[columns - 1], '\t') == NULL);
        CHECK(fields[0][0] && strlen(fields[0]) < sizeof names[0]);
        for (size_t i = 0; i < count; ++i) {
            CHECK(strcmp(fields[0], names[i]) != 0);
        }
        strcpy(names[count++], fields[0]);
        check_row(fields);
    }
    CHECK(!ferror(file) && count == rows);
    CHECK(fclose(file) == 0);
    printf("%s: %zu cases passed\n", path, count);
}

static unsigned digit(char c)
{
    const char *digits = "0123456789abcdef";
    const char *p = strchr(digits, c);
    CHECK(p && *p);
    return (unsigned)(p - digits);
}

/* A consumed list ends at NULL. A dash stands for an empty list. */
static const char *take_label(const char *list, const char *label)
{
    size_t length = strlen(label);
    CHECK(list && strncmp(list, label, length) == 0);
    if (!list[length]) {
        return NULL;
    }
    CHECK(list[length] == ',' && list[length + 1]);
    return list + length + 1;
}

#endif
