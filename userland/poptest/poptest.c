// poptest: popen() de novo, com pipe2/fork ja funcionando.
#include <stdio.h>
#include <string.h>
#include <errno.h>
int main(void) {
    printf("poptest3: inicio\n");
    FILE *f = popen("echo POPEN-OK", "r");
    if (!f) { printf("popen r falhou: errno=%d\n", errno); }
    else {
        char buf[64] = {0};
        if (fgets(buf, sizeof buf, f)) printf("popen r leu: %s", buf);
        else printf("popen r: fgets vazio errno=%d\n", errno);
        int rc = pclose(f);
        printf("pclose r rc=%d\n", rc);
    }
    FILE *g = popen("xkbcomp -w 1 -R/usr/share/X11/xkb -xkm - -o /tmp/poptest.xkm", "w");
    if (!g) { printf("popen w falhou: errno=%d\n", errno); return 0; }
    const char *src =
        "xkb_keymap {\n"
        "\txkb_keycodes \"evdev+aliases(qwerty)\" { include \"evdev+aliases(qwerty)\" };\n"
        "\txkb_types \"complete\" { include \"complete\" };\n"
        "\txkb_compat \"complete\" { include \"complete\" };\n"
        "\txkb_symbols \"pc+us+inet(evdev)\" { include \"pc+us+inet(evdev)\" };\n"
        "\txkb_geometry \"pc(pc105)\" { include \"pc(pc105)\" };\n"
        "};\n";
    size_t n = fwrite(src, 1, strlen(src), g);
    printf("fwrite keymap: %zu bytes\n", n);
    int rc2 = pclose(g);
    printf("pclose w rc=%d\n", rc2);
    FILE *h = fopen("/tmp/poptest.xkm", "rb");
    if (h) { fseek(h, 0, SEEK_END); long sz = ftell(h); fclose(h); printf("/tmp/poptest.xkm existe: %ld bytes\n", sz); }
    else printf("/tmp/poptest.xkm NAO existe: errno=%d\n", errno);
    printf("poptest3: fim\n");
    return 0;
}
