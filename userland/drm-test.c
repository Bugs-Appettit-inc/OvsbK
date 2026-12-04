// drm-test.c — teste do DRM minimo (/dev/dri/card0, Fase 7) no ORRA.
// ELF estatico, -nostdlib, syscalls Linux via `syscall`, sem libdrm
// e sem Mesa: valida o lado do kernel em isolamento.
// Passos: open -> VERSION -> GETPARAM (3D_FEATURES) -> GET_CAPS ->
// RESOURCE_CREATE -> MAP + mmap -> escreve padrao -> TRANSFER_TO_HOST
// -> EXECBUFFER (NOP virgl) -> WAIT -> TRANSFER_FROM_HOST -> compara
// o padrao lido de volta -> GEM_CLOSE -> "drm-test OK".
// Saida: 0 = OK; 1 = falha (imprime passo + errno); 3 = host sem
// virgl (GETPARAM = 0) — esperado com -vga virtio (sem GL).
// Base 0x02800000.
static long sys6(long num, long a1, long a2, long a3, long a4, long a5,
                 long a6) {
    long r;
    __asm__ volatile("syscall"
                     : "=a"(r)
                     : "a"(num), "D"(a1), "S"(a2), "d"(a3), "r"(a4), "r"(a5),
                       "r"(a6)
                     : "rcx", "r11", "memory");
    return r;
}
static long sys3(long num, long a1, long a2, long a3) {
    return sys6(num, a1, a2, a3, 0, 0, 0);
}
static long sys1(long num, long a1) {
    return sys6(num, a1, 0, 0, 0, 0, 0);
}

static void put(const char *s) {
    unsigned long n = 0;
    while (s[n])
        n++;
    sys3(1, 1, (long)s, (long)n);
}
static void put_num(long v) {
    char buf[24];
    int i = 0;
    unsigned long u;
    if (v < 0) {
        put("-");
        u = (unsigned long)(-v);
    } else {
        u = (unsigned long)v;
    }
    if (u == 0) {
        put("0");
        return;
    }
    while (u > 0) {
        buf[i++] = (char)('0' + (u % 10));
        u /= 10;
    }
    while (i > 0)
        sys3(1, 1, (long)&buf[--i], 1);
}
static void fail(int step, long e) {
    put("drm-test FAIL step ");
    put_num(step);
    put(" errno=");
    put_num(e);
    put("\n");
    sys1(231, 1);
    __builtin_unreachable();
}

// Ioctls DRM (linux/drm.h, linux/drm/virtgpu_drm.h).
#define DRM_IOCTL_VERSION 0xC0406400UL
#define DRM_IOCTL_GEM_CLOSE 0x40086409UL
#define DRM_IOCTL_VIRTGPU_MAP 0xC0106441UL
#define DRM_IOCTL_VIRTGPU_EXECBUFFER 0xC0206442UL
#define DRM_IOCTL_VIRTGPU_GETPARAM 0xC0106443UL
#define DRM_IOCTL_VIRTGPU_RESOURCE_CREATE 0xC0406444UL
#define DRM_IOCTL_VIRTGPU_RESOURCE_INFO 0xC0186445UL
#define DRM_IOCTL_VIRTGPU_TRANSFER_FROM_HOST 0xC0306446UL
#define DRM_IOCTL_VIRTGPU_TRANSFER_TO_HOST 0xC0306447UL
#define DRM_IOCTL_VIRTGPU_WAIT 0xC0086448UL
#define DRM_IOCTL_VIRTGPU_GET_CAPS 0xC0186449UL

// Constantes Gallium (Mesa 25.2.8, src/gallium/include/pipe/
// p_defines.h e src/util/format/u_formats.h — confirmadas no fonte):
// PIPE_TEXTURE_2D = 2, PIPE_FORMAT_B8G8R8A8_UNORM = 1,
// PIPE_BIND_RENDER_TARGET (1<<1) | PIPE_BIND_SAMPLER_VIEW (1<<3).
#define PIPE_TEXTURE_2D 2
#define PIPE_FORMAT_B8G8R8A8_UNORM 1
#define PIPE_BIND_RT_SV 0xA

// Virgl: cabecalho do comando = (tamanho em dwords << 16) | opcode,
// onde o tamanho e o numero de dwords DEPOIS do cabecalho (o vrend
// avanca len+1). O NOP e um unico dword 0x00000000 (len=0, opcode 0)
// e despacha para um handler dummy no vrend — e o check de submit
// sem precisar de framebuffer.
// (Um CLEAR real foi testado: despacha, mas o vrend falha com
// GL_INVALID_FRAMEBUFFER_OPERATION (1286) porque nenhum render
// target esta ligado no contexto — esperado sem framebuffer; a
// renderizacao de verdade e trabalho do cliente Mesa.)
#define VIRGL_NOP_LEN 1
static unsigned int virgl_nop[VIRGL_NOP_LEN] = { 0x00000000U };

__attribute__((used)) void _start(void) {
    static char namebuf[32];
    static unsigned char caps[512];
    // drm_version (64 bytes)
    static long ver[8];
    // drm_virtgpu_getparam (16 bytes)
    static long gp[2];
    // drm_virtgpu_get_caps (24 bytes)
    static long gcaps[3];
    // drm_virtgpu_resource_create (64 bytes)
    static unsigned int rc[16];
    // drm_virtgpu_map (16 bytes)
    static long map[2];
    // drm_virtgpu_execbuffer (32 bytes)
    static long eb[4];
    // drm_virtgpu_3d_transfer (48 bytes)
    static unsigned int tr[12];
    // drm_virtgpu_3d_wait (8 bytes)
    static unsigned int wt[2];
    static unsigned int bo_handle_arr[1];
    long r;
    int fd;
    unsigned int handle;
    unsigned long size;
    unsigned char *ptr;

    // 1. open("/dev/dri/card0", O_RDWR)
    r = sys6(257, -100, (long)"/dev/dri/card0", 2, 0, 0, 0);
    if (r < 0)
        fail(1, r);
    fd = (int)r;

    // 2. VERSION: name tem que ser "virtio_gpu"
    for (int i = 0; i < 8; i++)
        ver[i] = 0;
    ver[2] = 32; // name_len (offset 16)
    ver[3] = (long)namebuf; // name (offset 24)
    r = sys3(16, fd, (long)DRM_IOCTL_VERSION, (long)ver);
    if (r < 0)
        fail(2, r);
    if (namebuf[0] != 'v' || namebuf[1] != 'i' || namebuf[9] != 'u')
        fail(2, -100);

    // 3. GETPARAM VIRTGPU_PARAM_3D_FEATURES (1). O campo `value` do
    // struct e um PONTEIRO p/ onde o kernel escreve o valor (o driver
    // real faz copy_to_user do int p/ esse endereco); ler gp[1] depois
    // do ioctl da o endereco, nao o valor.
    static unsigned long gp_val;
    gp[0] = 1;
    gp[1] = (long)&gp_val;
    gp_val = 0;
    r = sys3(16, fd, (long)DRM_IOCTL_VIRTGPU_GETPARAM, (long)gp);
    if (r < 0)
        fail(3, r);
    if (gp_val == 0) {
        put("drm-test: host sem virgl (rode com -device "
            "virtio-gpu-gl-pci + display GL)\n");
        sys1(231, 3);
        __builtin_unreachable();
    }

    // 4. GET_CAPS virgl (id 1, ver 1). Layout: id u32 @0, ver u32 @4,
    // addr u64 @8, size u32 @16, pad @20.
    gcaps[0] = 1 | (1L << 32); // id=1, ver=1
    gcaps[1] = (long)caps;     // addr
    gcaps[2] = 512;            // size
    r = sys3(16, fd, (long)DRM_IOCTL_VIRTGPU_GET_CAPS, (long)gcaps);
    if (r < 0)
        fail(4, r);

    // 5. RESOURCE_CREATE 256x256 2D
    for (int i = 0; i < 16; i++)
        rc[i] = 0;
    rc[0] = PIPE_TEXTURE_2D;
    rc[1] = PIPE_FORMAT_B8G8R8A8_UNORM;
    rc[2] = PIPE_BIND_RT_SV;
    rc[3] = 256; // width
    rc[4] = 256; // height
    rc[5] = 1;   // depth
    rc[6] = 1;   // array_size
    rc[7] = 0;   // last_level
    rc[8] = 0;   // nr_samples
    rc[9] = 0;   // flags
    rc[10] = 0;  // bo_handle (in)
    r = sys3(16, fd, (long)DRM_IOCTL_VIRTGPU_RESOURCE_CREATE, (long)rc);
    if (r < 0)
        fail(5, r);
    handle = rc[10]; // bo_handle (out)
    if (handle == 0)
        fail(5, -101);
    if (rc[11] == 0)
        fail(5, -102); // res_handle
    size = rc[12]; // size u32 @48 (layout real: 13 u32)
    if (size < 256UL * 256 * 4)
        fail(5, -103);
    if (rc[13] != 1024)
        fail(5, -104); // stride u32 @52

    // 6. MAP + mmap + escreve o padrao. Layout REAL do
    // drm_virtgpu_map: u64 offset @0 (saida), u32 handle @8, u32 pad
    // @12 — handle e a metade baixa de map[1], offset e map[0].
    map[0] = 0;
    map[1] = handle;
    r = sys3(16, fd, (long)DRM_IOCTL_VIRTGPU_MAP, (long)map);
    if (r < 0)
        fail(6, r);
    if (map[0] == 0)
        fail(6, -105);
    r = sys6(9, 0, (long)size, 3, 1, fd, map[0]); // mmap SHARED
    if (r <= 0)
        fail(6, r);
    ptr = (unsigned char *)r;
    ((unsigned int *)ptr)[0] = 0xFF00FF00U;
    ((unsigned int *)ptr)[1] = 0x12345678U;

    // 7. TRANSFER_TO_HOST (box 256x256, stride 1024)
    for (int i = 0; i < 12; i++)
        tr[i] = 0;
    tr[0] = handle;
    tr[4] = 256; // box.w
    tr[5] = 256; // box.h
    tr[6] = 1;   // box.d
    tr[10] = 1024; // stride @40
    r = sys3(16, fd, (long)DRM_IOCTL_VIRTGPU_TRANSFER_TO_HOST, (long)tr);
    if (r < 0)
        fail(7, r);

    // 8. EXECBUFFER com um NOP virgl (check de submit). Layout: flags u32 @0, size u32
    // @4, command u64 @8, bo_handles u64 @16, num u32 @24, fence_fd
    // s32 @28.
    bo_handle_arr[0] = handle;
    eb[0] = ((long)(VIRGL_NOP_LEN * 4) << 32); // flags=0, size=4
    eb[1] = (long)virgl_nop; // command @8
    eb[2] = (long)bo_handle_arr; // bo_handles @16
    eb[3] = 1 | (0xFFFFFFFFL << 32); // num=1, fence_fd=-1
    r = sys3(16, fd, (long)DRM_IOCTL_VIRTGPU_EXECBUFFER, (long)eb);
    if (r < 0)
        fail(8, r);

    // 9. WAIT
    wt[0] = handle;
    wt[1] = 0;
    r = sys3(16, fd, (long)DRM_IOCTL_VIRTGPU_WAIT, (long)wt);
    if (r < 0)
        fail(9, r);

    // 10. TRANSFER_FROM_HOST e compara o padrao
    for (int i = 0; i < 12; i++)
        tr[i] = 0;
    tr[0] = handle;
    tr[4] = 256;
    tr[5] = 256;
    tr[6] = 1;
    tr[10] = 1024;
    r = sys3(16, fd, (long)DRM_IOCTL_VIRTGPU_TRANSFER_FROM_HOST,
             (long)tr);
    if (r < 0)
        fail(10, r);
    if (((unsigned int *)ptr)[0] != 0xFF00FF00U ||
        ((unsigned int *)ptr)[1] != 0x12345678U)
        fail(10, -106);

    // 11. GEM_CLOSE + close + OK
    {
        unsigned int cl[2];
        cl[0] = handle;
        cl[1] = 0;
        r = sys3(16, fd, (long)DRM_IOCTL_GEM_CLOSE, (long)cl);
        if (r < 0)
            fail(11, r);
    }
    sys1(3, fd);
    put("drm-test OK\n");
    sys1(231, 0);
    __builtin_unreachable();
}
