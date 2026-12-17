#ifndef OPERATIONS_H
#define OPERATIONS_H

#include <regex.h>

// Заменяет все совпадения regex в строке source на replacement.
// Возвращает новую строку (вызывающий должен освободить) или NULL при ошибке памяти.
char *replace_all(const char *source, regex_t *regex, const char *replacement);

// Применяет sed-команду ('s/шаблон/текст/' или '/шаблон/d') к файлу.
// Возвращает 0 при успехе, ненулевое значение при ошибке.
int process_sed_command(const char *filename, const char *command);

#endif
