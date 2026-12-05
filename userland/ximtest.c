// OvsbOS ORRA - Teste do XIM (diagnostico do teclado do st).
//
// O st usa XmbLookupString se tiver um contexto de entrada (xic)
// criado por XOpenIM+XCreateIC; sem XIM, usa XLookupString. Se o
// XOpenIM retornar um XIM valido mas nao houver servidor de metodo de
// entrada de verdade, o XmbLookupString pode devolver len=0 p/ todas
// as teclas — e o st descarta tudo (nem atalho, nem ttywrite).
// Este teste imprime se XOpenIM/XCreateIC tem exito no nosso Xfbdev.
// Uso: ximtest  (roda com o X no ar, ex. pelo xstart).
// Base 0x31600000 (livre: xevtest 0x31500000).

#include <stdio.h>
#include <stdlib.h>
#include <X11/Xlib.h>

int main(void) {
    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) {
        printf("ximtest: sem DISPLAY\n");
        return 1;
    }
    XIM xim = XOpenIM(dpy, NULL, NULL, NULL);
    printf("ximtest: XOpenIM = %p (%s)\n", (void *)xim, xim ? "OK (tem XIM)" : "NULL (sem XIM)");
    if (xim) {
        XIC xic = XCreateIC(xim, XNInputStyle,
                            XIMPreeditNothing | XIMStatusNothing,
                            XNClientWindow, DefaultRootWindow(dpy),
                            NULL);
        printf("ximtest: XCreateIC = %p (%s)\n", (void *)xic, xic ? "OK (xic criado)" : "NULL (sem xic)");
        if (xic)
            XDestroyIC(xic);
        XCloseIM(xim);
    }
    printf("ximtest: XMODIFIERS=%s\n", getenv("XMODIFIERS") ? getenv("XMODIFIERS") : "(null)");
    XCloseDisplay(dpy);
    return 0;
}
