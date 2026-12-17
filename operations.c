#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <regex.h>
#include "operations.h"

// Вспомогательная функция: гарантирует, что в буфере *buf достаточно места
// для записи need байт (включая '\0'). При необходимости расширяет буфер.
// Возвращает 0 при успехе, -1 при ошибке выделения памяти.
static int ensure_capacity(char **buf, size_t *cap, size_t need) {
    if (*cap >= need) {
        return 0;
    }
    size_t new_cap = *cap ? *cap : 64;
    while (new_cap < need) {
        new_cap *= 2;
    }
    char *tmp = realloc(*buf, new_cap);
    if (!tmp) {
        return -1;
    }
    *buf = tmp;
    *cap = new_cap;
    return 0;
}

char *replace_all(const char *source, regex_t *regex, const char *replacement) {
    size_t cap = strlen(source) + strlen(replacement) + 64;
    char *result = malloc(cap);
    if (!result) return NULL;
    size_t out_len = 0;
    result[0] = '\0';

    const char *cursor = source;
    regmatch_t match;
    int eflags = 0;   // первый вызов — без флагов

    while (*cursor != '\0' && regexec(regex, cursor, 1, &match, eflags) == 0) {
        size_t prefix_len = (size_t)match.rm_so;
        size_t match_len = (size_t)(match.rm_eo - match.rm_so);
        size_t rep_len = strlen(replacement);

        // 1. Копируем текст до совпадения
        if (ensure_capacity(&result, &cap, out_len + prefix_len + 1) != 0) {
            free(result); return NULL;
        }
        if (prefix_len > 0) {
            memcpy(result + out_len, cursor, prefix_len);
            out_len += prefix_len;
        }

        // 2. Копируем замену
        if (ensure_capacity(&result, &cap, out_len + rep_len + 1) != 0) {
            free(result); return NULL;
        }
        if (rep_len > 0) {
            memcpy(result + out_len, replacement, rep_len);
            out_len += rep_len;
        }

        // 3. Двигаем курсор
        if (match_len == 0) {
            // Пустое совпадение: копируем следующий байт и переходим за него
            if (cursor[prefix_len] != '\0') {
                if (ensure_capacity(&result, &cap, out_len + 2) != 0) {
                    free(result); return NULL;
                }
                result[out_len++] = cursor[prefix_len];
                cursor += prefix_len + 1;
            } else {
                // Достигли конца строки после пустого совпадения
                // (например, $ заменился — дальше идти некуда)
                cursor += prefix_len;
                break;
            }
        } else {
            cursor += (size_t)match.rm_eo;
        }

        // После первого шага начало cursor — уже не начало строки
        eflags = REG_NOTBOL;
    }

    // 4. Копируем остаток
    size_t rest_len = strlen(cursor);
    if (ensure_capacity(&result, &cap, out_len + rest_len + 1) != 0) {
        free(result); return NULL;
    }
    if (rest_len > 0) {
        memcpy(result + out_len, cursor, rest_len);
        out_len += rest_len;
    }

    result[out_len] = '\0';
    return result;
}

int process_sed_command(const char *filename, const char *command) {
    fprintf(stderr, "DEBUG: command=[%s], len=%zu, first=%d ('%c')\n",
            command, strlen(command),
            (unsigned char)command[0],
            command[0] ? command[0] : '?');
    if (!command || !*command) {
        fprintf(stderr, "Empty command\n");
        return 1;
    }

    char type = ' ';
    char pattern_str[1024] = {0};
    char replacement[1024] = {0};

    // Разбор команды
    if (command[0] == '/') {
        size_t len = strlen(command);
        if (len >= 3 && command[len - 1] == 'd') {
            type = 'd';
            size_t pat_len = len - 3;
            if (pat_len >= sizeof(pattern_str)) {
                fprintf(stderr, "Pattern too long\n");
                return 1;
            }
            memcpy(pattern_str, command + 1, pat_len);
            pattern_str[pat_len] = '\0';
        }
    } else if (command[0] == 's' && command[1] == '/') {
        type = 's';
        const char *pat_start = command + 2;
        const char *second_slash = strchr(pat_start, '/');
        if (!second_slash) {
            fprintf(stderr, "Invalid s/// command: missing second '/'\n");
            return 1;
        }
        size_t pat_len = (size_t)(second_slash - pat_start);
        if (pat_len >= sizeof(pattern_str)) {
            fprintf(stderr, "Pattern too long\n");
            return 1;
        }
        memcpy(pattern_str, pat_start, pat_len);
        pattern_str[pat_len] = '\0';

        const char *rep_start = second_slash + 1;
        const char *third_slash = strchr(rep_start, '/');
        size_t rep_len = third_slash ? (size_t)(third_slash - rep_start) : strlen(rep_start);
        if (rep_len >= sizeof(replacement)) {
            fprintf(stderr, "Replacement too long\n");
            return 1;
        }
        memcpy(replacement, rep_start, rep_len);
        replacement[rep_len] = '\0';
    }

    if (type == ' ') {
        fprintf(stderr, "Invalid command format. Use s/old/new/ or /old/d\n");
        return 1;
    }

    // Компилируем регулярное выражение один раз
    regex_t regex;
    if (regcomp(&regex, pattern_str, REG_EXTENDED) != 0) {
        fprintf(stderr, "Could not compile regex: %s\n", pattern_str);
        return 1;
    }

    FILE *src = fopen(filename, "r");
    if (!src) {
        perror("Error opening source file");
        regfree(&regex);
        return 1;
    }

    char temp_filename[512];
    snprintf(temp_filename, sizeof(temp_filename), "%s.tmp", filename);
    FILE *dest = fopen(temp_filename, "w");
    if (!dest) {
        perror("Error opening temp file");
        fclose(src);
        regfree(&regex);
        return 1;
    }

    char line[4096];
    int had_error = 0;

    while (fgets(line, sizeof(line), src) != NULL) {
        // Обрезаем \n и \r
        size_t content_len = strcspn(line, "\n");
        int has_newline = (line[content_len] == '\n');
        line[content_len] = '\0';
        if (content_len > 0 && line[content_len - 1] == '\r') {
            line[content_len - 1] = '\0';
        }

        if (type == 'd') {
            if (regexec(&regex, line, 0, NULL, 0) != 0) {
                fputs(line, dest);
                if (has_newline) fputc('\n', dest);
            }
        } else if (type == 's') {
            char *new_line = replace_all(line, &regex, replacement);
            if (!new_line) {
                fprintf(stderr, "Memory allocation error\n");
                had_error = 1;
                break;
            }
            fputs(new_line, dest);
            if (has_newline) fputc('\n', dest);
            free(new_line);
        }
    }

    fclose(src);
    fclose(dest);
    regfree(&regex);

    if (had_error) {
        remove(temp_filename);
        return 1;
    }

    // Атомарная замена (с обходом особенности Windows)
    if (rename(temp_filename, filename) != 0) {
        remove(filename);
        if (rename(temp_filename, filename) != 0) {
            perror("Error renaming file");
            remove(temp_filename);
            return 1;
        }
    }

    return 0;
}
