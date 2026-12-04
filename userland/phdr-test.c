// phdr-test.c — diagnostico do dladdr/dl_iterate_phdr no ORRA.
// O Mesa (virgl_disk_cache_create) depende de build_id_find_nhdr_for_addr,
// que usa dladdr + dl_iterate_phdr; se um dos dois falha, o note do
// build-id volta NULL e o virgl trava no sha1 com note NULL.
// Uso: `phdrtest` no shell. Saida 0 = OK.
#define _GNU_SOURCE
#include <stdio.h>
#include <link.h>
#include <dlfcn.h>
#include <threads.h>

static int cb(struct dl_phdr_info *info, size_t size, void *data) {
    (void)size; (void)data;
    printf("phdr-test: obj addr=%lx name=[%s] phnum=%d phdr=%p\n",
           (unsigned long)info->dlpi_addr,
           info->dlpi_name ? info->dlpi_name : "(null)",
           info->dlpi_phnum, (void *)info->dlpi_phdr);
    for (int i = 0; i < info->dlpi_phnum; i++)
        printf("phdr-test:   [%d] type=%u vaddr=%lx filesz=%lu\n", i,
               (unsigned)info->dlpi_phdr[i].p_type,
               (unsigned long)info->dlpi_phdr[i].p_vaddr,
               (unsigned long)info->dlpi_phdr[i].p_filesz);
    return 0;
}

static int foo(void) { return 42; }

int main(void) {
    printf("phdr-test: start foo=%p\n", (void *)foo);
    fflush(stdout);
    Dl_info di;
    int r = dladdr((void *)foo, &di);
    printf("phdr-test: dladdr=%d fbase=%p fname=[%s] sname=[%s]\n", r,
           di.dli_fbase, di.dli_fname ? di.dli_fname : "(null)",
           di.dli_sname ? di.dli_sname : "(null)");
    fflush(stdout);
    dl_iterate_phdr(cb, NULL);
    printf("phdr-test: OK\n");
    fflush(stdout);
    // Teste do mtx_init (o Mesa trava em mtx_init recursivo no
    // _mesa_init_shared_handles): struct assignment simples no musl.
    static mtx_t m1, m2;
    printf("phdr-test: mtx_init plain...\n");
    fflush(stdout);
    mtx_init(&m1, mtx_plain);
    printf("phdr-test: mtx_init plain ok\n");
    fflush(stdout);
    printf("phdr-test: mtx_init recursive...\n");
    fflush(stdout);
    mtx_init(&m2, mtx_plain | mtx_recursive);
    printf("phdr-test: mtx_init recursive ok\n");
    fflush(stdout);
    mtx_lock(&m2);
    printf("phdr-test: mtx_lock recursive ok\n");
    fflush(stdout);
    mtx_unlock(&m2);
    printf("phdr-test: mtx_unlock recursive ok\n");
    fflush(stdout);
    return 0;
}
