/* Offline check of src/tr.c: reads English lines (one per line, UTF-8) on stdin, prints "EN\tES" for each.
 * Build + run: tools/trtest.sh < lines.txt   ("tr miss" pieces go to stderr). */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

wchar_t g_mod_dir[MAX_PATH];
int lang_code(void) { return 5; }
int lang_known(void) { return 1; }
char *to_utf8(const wchar_t *w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *s = (char *)malloc(n > 0 ? (size_t)n : 1);
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL); else s[0] = 0;
    return s;
}
wchar_t *from_utf8(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = (wchar_t *)malloc(sizeof(wchar_t) * (n > 0 ? (size_t)n : 1));
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n); else w[0] = 0;
    return w;
}
void log_line(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap); fputc('\n', stderr);
}
wchar_t *tr_text(const wchar_t *text);

int main(int argc, char **argv) {
    /* argv[1]: the folder holding lang\es.tsv (data\) */
    MultiByteToWideChar(CP_UTF8, 0, argc > 1 ? argv[1] : "data\\", -1, g_mod_dir, MAX_PATH);
    char line[4096];
    while (fgets(line, sizeof line, stdin)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0]) continue;
        wchar_t *w = from_utf8(line);
        wchar_t *t = tr_text(w);
        char *u = to_utf8(t ? t : w);
        printf("%s\t%s\n", line, u);
        fflush(stdout);
        free(u); free(t); free(w);
    }
    return 0;
}
