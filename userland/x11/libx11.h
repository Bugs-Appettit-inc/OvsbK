// libx11.h — Cliente X11 mínimo (subconjunto do protocolo X11, Fase 6).
//
// Fala com o servidor X nativo (userland/x11/server.c) via socket Unix
// (/tmp/.X11-unix/X0) usando o protocolo X11 (little-endian).
// Subconjunto implementado: setup, CreateWindow/Map/Unmap/Destroy,
// ConfigureWindow, ChangeWindowAttributes, CreateGC/ChangeGC/FreeGC,
// PolyFillRectangle, PolyLine, PolySegment, PolyText8, ImageText8,
// ClearArea, CopyArea, SetInputFocus/GetInputFocus, QueryPointer,
// InternAtom/ChangeProperty/GetProperty (mínimo, p/ WM_NAME),
// eventos Expose/Key/Button/Motion/Configure/Map/Focus/ClientMessage.
//
// Não é a libX11 real — é uma API pequena e compatível em espírito,
// suficiente para o WM e o terminal. Sem libxcb, sem Xlib completa.

#ifndef ORRA_LIBX11_H
#define ORRA_LIBX11_H

// -nostdlib: sem stddef.h.
typedef unsigned long size_t;

// Opcodes de request (X11).
#define X_CreateWindow 1
#define X_ChangeWindowAttributes 2
#define X_GetWindowAttributes 3
#define X_DestroyWindow 4
#define X_DestroySubwindows 5
#define X_ChangeSaveSet 6
#define X_ReparentWindow 7
#define X_MapWindow 8
#define X_MapSubwindows 9
#define X_UnmapWindow 10
#define X_UnmapSubwindows 11
#define X_ConfigureWindow 12
#define X_CirculateWindow 13
#define X_GetGeometry 14
#define X_QueryTree 15
#define X_InternAtom 16
#define X_GetAtomName 17
#define X_ChangeProperty 18
#define X_DeleteProperty 19
#define X_GetProperty 20
#define X_ListProperties 21
#define X_SetSelectionOwner 22
#define X_GetSelectionOwner 23
#define X_ConvertSelection 24
#define X_SendEvent 25
#define X_GrabPointer 26
#define X_UngrabPointer 27
#define X_GrabButton 28
#define X_UngrabButton 29
#define X_ChangeActivePointerGrab 30
#define X_GrabKeyboard 31
#define X_UngrabKeyboard 32
#define X_GrabKey 33
#define X_UngrabKey 34
#define X_AllowEvents 35
#define X_GrabServer 36
#define X_UngrabServer 37
#define X_QueryPointer 38
#define X_GetMotionEvents 39
#define X_TranslateCoords 40
#define X_WarpPointer 41
#define X_SetInputFocus 42
#define X_GetInputFocus 43
#define X_QueryKeymap 44
#define X_OpenFont 45
#define X_CloseFont 46
#define X_QueryFont 47
#define X_QueryTextExtents 48
#define X_ListFonts 49
#define X_ListFontsWithInfo 50
#define X_SetFontPath 51
#define X_GetFontPath 52
#define X_CreatePixmap 53
#define X_FreePixmap 54
#define X_CreateGC 55
#define X_ChangeGC 56
#define X_CopyGC 57
#define X_SetDashes 58
#define X_SetClipRectangles 59
#define X_FreeGC 60
#define X_ClearArea 61
#define X_CopyArea 62
#define X_CopyPlane 63
#define X_PolyPoint 64
#define X_PolyLine 65
#define X_PolySegment 66
#define X_PolyRectangle 67
#define X_PolyArc 68
#define X_FillPoly 69
#define X_PolyFillRectangle 70
#define X_PolyFillArc 71
#define X_PutImage 72
#define X_GetImage 73
#define X_PolyText8 74
#define X_PolyText16 75
#define X_ImageText8 76
#define X_ImageText16 77
#define X_CreateColormap 78
#define X_FreeColormap 79
#define X_CopyColormapAndFree 80
#define X_InstallColormap 81
#define X_UninstallColormap 82
#define X_ListInstalledColormaps 83
#define X_AllocColor 84
#define X_AllocNamedColor 85
#define X_AllocColorCells 86
#define X_AllocColorPlanes 87
#define X_FreeColors 88
#define X_StoreColors 89
#define X_StoreNamedColor 90
#define X_QueryColors 91
#define X_LookupColor 92
#define X_CreateCursor 93
#define X_CreateGlyphCursor 94
#define X_FreeCursor 95
#define X_RecolorCursor 96
#define X_QueryBestSize 97
#define X_QueryExtension 98
#define X_ListExtensions 99
#define X_ChangeKeyboardMapping 100
#define X_GetKeyboardMapping 101
#define X_ChangeKeyboardControl 102
#define X_GetKeyboardControl 103
#define X_Bell 104
#define X_ChangePointerControl 105
#define X_GetPointerControl 106
#define X_SetScreenSaver 107
#define X_GetScreenSaver 108
#define X_ChangeHosts 109
#define X_ListHosts 110
#define X_SetAccessControl 111
#define X_SetCloseDownMode 112
#define X_KillClient 113
#define X_RotateProperties 114
#define X_ForceScreenSaver 115
#define X_SetPointerMapping 116
#define X_GetPointerMapping 117
#define X_SetModifierMapping 118
#define X_GetModifierMapping 119
#define X_NoOperation 127

// Códigos de evento (X11).
#define KeyPress 2
#define KeyRelease 3
#define ButtonPress 4
#define ButtonRelease 5
#define MotionNotify 6
#define EnterNotify 7
#define LeaveNotify 8
#define FocusIn 9
#define FocusOut 10
#define KeymapNotify 11
#define Expose 12
#define GraphicsExpose 13
#define NoExpose 14
#define VisibilityNotify 15
#define CreateNotify 16
#define DestroyNotify 17
#define UnmapNotify 18
#define MapNotify 19
#define MapRequest 20
#define ReparentNotify 21
#define ConfigureNotify 22
#define ConfigureRequest 23
#define GravityNotify 24
#define ResizeRequest 25
#define CirculateNotify 26
#define CirculateRequest 27
#define PropertyNotify 28
#define SelectionClear 29
#define SelectionRequest 30
#define SelectionNotify 31
#define ColormapNotify 32
#define ClientMessage 33
#define MappingNotify 34

// Máscaras de evento (event-mask).
#define KeyPressMask (1 << 0)
#define KeyReleaseMask (1 << 1)
#define ButtonPressMask (1 << 2)
#define ButtonReleaseMask (1 << 3)
#define EnterWindowMask (1 << 4)
#define LeaveWindowMask (1 << 5)
#define PointerMotionMask (1 << 6)
#define PointerMotionHintMask (1 << 7)
#define Button1MotionMask (1 << 8)
#define Button2MotionMask (1 << 9)
#define Button3MotionMask (1 << 10)
#define Button4MotionMask (1 << 11)
#define Button5MotionMask (1 << 12)
#define ButtonMotionMask (1 << 13)
#define KeymapStateMask (1 << 14)
#define ExposureMask (1 << 15)
#define VisibilityChangeMask (1 << 16)
#define StructureNotifyMask (1 << 17)
#define ResizeRedirectMask (1 << 18)
#define SubstructureNotifyMask (1 << 19)
#define SubstructureRedirectMask (1 << 20)
#define FocusChangeMask (1 << 21)
#define PropertyChangeMask (1 << 22)
#define ColormapChangeMask (1 << 23)
#define OwnerGrabButtonMask (1 << 24)

// Máscaras de ConfigureWindow.
#define CWX (1 << 0)
#define CWY (1 << 1)
#define CWWidth (1 << 2)
#define CWHeight (1 << 3)
#define CWBorderWidth (1 << 4)
#define CWSibling (1 << 5)
#define CWStackMode (1 << 6)

// Máscaras de CreateWindow / ChangeWindowAttributes.
#define CWBackPixmap (1 << 0)
#define CWBackPixel (1 << 1)
#define CWBorderPixmap (1 << 2)
#define CWBorderPixel (1 << 3)
#define CWBitGravity (1 << 4)
#define CWWinGravity (1 << 5)
#define CWBackingStore (1 << 6)
#define CWBackingPlanes (1 << 7)
#define CWBackingPixel (1 << 8)
#define CWOverrideRedirect (1 << 9)
#define CWSaveUnder (1 << 10)
#define CWEventMask (1 << 11)
#define CWDontPropagate (1 << 12)
#define CWColormap (1 << 13)
#define CWCursor (1 << 14)

// Máscaras de GC.
#define GCForeground (1 << 2)
#define GCBackground (1 << 3)
#define GCFont (1 << 14)

// Botões do mouse.
#define Button1 1
#define Button2 2
#define Button3 3
#define Button4 4 // scroll up
#define Button5 5 // scroll down

// Teclas (keysyms, X11) — subconjunto.
#define XK_Return 0xFF0D
#define XK_Escape 0xFF1B
#define XK_BackSpace 0xFF08
#define XK_Tab 0xFF09
#define XK_Left 0xFF51
#define XK_Up 0xFF52
#define XK_Right 0xFF53
#define XK_Down 0xFF54
#define XK_Delete 0xFFFF
#define XK_Home 0xFF50
#define XK_End 0xFF57
#define XK_F1 0xFFBE
#define XK_F4 0xFFC1

// Átomos pré-definidos (X11).
#define XA_WM_NAME 39
#define XA_WM_CLASS 67
#define XA_WM_PROTOCOLS 68
#define XA_WM_DELETE_WINDOW 69

typedef unsigned int XID;
typedef unsigned int Window;
typedef unsigned int Pixmap;
typedef unsigned int Cursor;
typedef unsigned int Colormap;
typedef unsigned int GContext;
typedef unsigned int Atom;
typedef unsigned int Time;
typedef unsigned int KeyCode;
typedef unsigned int KeySym;

#define XNone 0L
#define XParentRelative 1L
#define XCopyFromParent 0L
#define XPointerRoot 1L
#define XRevertToParent 2

// Evento genérico (32 bytes, formato X11).
typedef struct {
    unsigned char type; // código do evento (2..34)
    unsigned char detail; // keycode / botão / etc.
    unsigned short sequence;
    unsigned int time;
    unsigned int root;
    unsigned int event; // janela que recebe o evento
    unsigned int child;
    short root_x, root_y;
    short event_x, event_y;
    unsigned short state;
    unsigned char same_screen;
    unsigned char pad;
    // Para Expose/Configure/Map: os campos acima são reinterpretados
    // (ver XEventUnion). Para ClientMessage: data[5].
    unsigned int extra[2];
} XEvent;

// Display (conexão com o servidor).
typedef struct {
    int fd; // socket Unix
    unsigned int root; // janela raiz
    unsigned int white_pixel, black_pixel;
    int width, height; // tamanho da tela (px)
    unsigned int rid_base; // base de resource-id
    unsigned int rid_next; // próximo id a alocar
    unsigned char buf[8192]; // buffer de leitura de eventos
    int buf_len, buf_pos;
    XEvent pending[16]; // eventos lidos enquanto se esperava um reply
    int npending;
} Display;

Display *XOpenDisplay(const char *name);
void XCloseDisplay(Display *d);
unsigned int XAllocID(Display *d);

// Janelas.
Window XCreateSimpleWindow(Display *d, Window parent, int x, int y,
                           unsigned int w, unsigned int h,
                           unsigned int border, unsigned long border_pixel,
                           unsigned long background_pixel);
Window XCreateWindow(Display *d, Window parent, int x, int y,
                     unsigned int w, unsigned int h, unsigned int border,
                     unsigned int klass, unsigned long event_mask,
                     unsigned long background_pixel, int override_redirect);
void XMapWindow(Display *d, Window w);
void XUnmapWindow(Display *d, Window w);
void XDestroyWindow(Display *d, Window w);
void XMoveWindow(Display *d, Window w, int x, int y);
void XResizeWindow(Display *d, Window w, unsigned int width,
                   unsigned int height);
void XMoveResizeWindow(Display *d, Window w, int x, int y,
                       unsigned int width, unsigned int height);
void XRaiseWindow(Display *d, Window w);
void XSetWindowBackground(Display *d, Window w, unsigned long pixel);
void XSelectInput(Display *d, Window w, long event_mask);
void XSetInputFocus(Display *d, Window focus);
void XSetWMName(Display *d, Window w, const char *name);
void XStoreName(Display *d, Window w, const char *name);

// GC e desenho.
GContext XCreateGC(Display *d, unsigned long foreground,
                   unsigned long background);
void XSetForeground(Display *d, GContext gc, unsigned long fg);
void XSetBackground(Display *d, GContext gc, unsigned long bg);
void XFreeGC(Display *d, GContext gc);
void XFillRectangle(Display *d, Window w, GContext gc, int x, int y,
                    unsigned int width, unsigned int height);
void XDrawLine(Display *d, Window w, GContext gc, int x1, int y1, int x2,
               int y2);
void XDrawRectangle(Display *d, Window w, GContext gc, int x, int y,
                    unsigned int width, unsigned int height);
void XDrawString(Display *d, Window w, GContext gc, int x, int y,
                 const char *str);
void XClearWindow(Display *d, Window w);
void XClearArea(Display *d, Window w, int x, int y, unsigned int width,
                unsigned int height, int exposures);

// Eventos.
int XPending(Display *d);
void XNextEvent(Display *d, XEvent *ev);
int XCheckEvent(Display *d, XEvent *ev); // 1 se havia evento, 0 se não
void XFlush(Display *d);

// Utilidades.
unsigned long XRGB(unsigned char r, unsigned char g, unsigned char b);
KeySym XKeycodeToKeysym(Display *d, KeyCode kc);
int XKeycodeToChar(KeyCode kc, int shift, char *out); // 1 se imprimível, 0 se não
int XGetWMName(Display *d, Window w, char *buf, int buflen);

// Syscalls úteis re-exportadas (evita duplicar o asm em wm/term).
long orra_fork(void);
long orra_waitpid(long pid, int *st);
long orra_execve(const char *p, char *const *argv);
void orra_exit(int c);
long orra_brk(void *a);
long orra_mmap(void *a, size_t n, int pr, int fl, int fd, long off);
long orra_write(int fd, const void *buf, size_t n);

#endif
