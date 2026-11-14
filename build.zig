// OvsbMk (OvsbK) - build.zig do kernel isolado (Zig 0.17)
// Sistemas de build: o kernel e compilado num unico module graph. src/main.zig
// importa kernel/kmain.zig, que por sua vez importa process, memory, idt,
// tss, syscall, drivers, mouse e keyboard. Todos num unico grafo de modulos,
// sem a duplicacao de globais entre objetos separados.
//
// Objetos C/ASM (userland_stub, virtio_gpu, serial, vesa, boot, isr_entry,
// context_switch) sao linkados estaticamente no final. O linker.ld posiciona
// .text/.rodata/.data a partir de 0x08000000. Sem pasta userland: as entradas
// ovsb_compositor_entry/ovsb_shell_entry vem de src/userland_stub.c.

const std = @import("std");

pub fn build(b: *std.Build) void {
    // CPU baseline x86_64 (sem AVX/SSE2 vectorizado) para kernel bare-metal
    const target = b.standardTargetOptions(.{
        .default_target = .{ .cpu_arch = .x86_64, .os_tag = .freestanding },
    });
    const optimize = b.standardOptimizeOption(.{});

    const name = "kernel";

    // Kernel como UNGICO objeto Zig: src/main.zig e todos os modulos que
    // ele importa sao compilados juntos no mesmo module graph. Isso evita
    // que globais (process_list, current_pid, next_pid...) sejam duplicadas
    // entre objetos compilados separadamente.
    const kernel_core = create_object(b, name, "src/main.zig", target, optimize);

    const kernel_exe = b.addExecutable(.{
        .name = name,
        .root_module = b.createModule(.{
            .root_source_file = null,
            .target = target,
            .optimize = optimize,
            .link_libc = false,
            .link_libcpp = false,
        }),
    });

    // Insere o objeto do kernel no root module (um unico modulo com tudo).
    kernel_exe.root_module.addObject(kernel_core);

    // Objetos C/ASM precompilados (via Makefile) linkados estaticamente.
    kernel_exe.root_module.link_objects.append(
        kernel_exe.root_module.owner.graph.arena,
        .{ .static_path = b.path("build/virtio_gpu.o") },
    ) catch {};
    kernel_exe.root_module.link_objects.append(
        kernel_exe.root_module.owner.graph.arena,
        .{ .static_path = b.path("build/serial.o") },
    ) catch {};
    kernel_exe.root_module.link_objects.append(
        kernel_exe.root_module.owner.graph.arena,
        .{ .static_path = b.path("build/vesa.o") },
    ) catch {};
    kernel_exe.root_module.link_objects.append(
        kernel_exe.root_module.owner.graph.arena,
        .{ .static_path = b.path("build/userland_stub.o") },
    ) catch {};
    kernel_exe.root_module.link_objects.append(
        kernel_exe.root_module.owner.graph.arena,
        .{ .static_path = b.path("build/boot.o") },
    ) catch {};
    kernel_exe.root_module.link_objects.append(
        kernel_exe.root_module.owner.graph.arena,
        .{ .static_path = b.path("build/isr_entry.o") },
    ) catch {};
    kernel_exe.root_module.link_objects.append(
        kernel_exe.root_module.owner.graph.arena,
        .{ .static_path = b.path("build/context_switch.o") },
    ) catch {};

    kernel_exe.linker_script = b.path("src/boot/linker.ld");

    // Desabilita build-id para o GRUB detectar Multiboot2 no offset 0
    kernel_exe.build_id = null;

    // Instala o kernel em zig-out/boot/
    const install_kernel = b.addInstallArtifact(kernel_exe, .{
        .dest_dir = .{ .override = .{ .custom = "boot" } },
    });
    b.getInstallStep().dependOn(&install_kernel.step);
}

fn create_object(
    b: *std.Build,
    name: []const u8,
    src: []const u8,
    target: std.Build.ResolvedTarget,
    optimize: std.builtin.Optimize,
) *std.Build.Step.Compile {
    const mod = b.createModule(.{
        .root_source_file = b.path(src),
        .target = target,
        .optimize = optimize,
        .link_libc = false,
        .link_libcpp = false,
    });
    const obj = b.addObject(.{
        .name = name,
        .root_module = mod,
    });
    return obj;
}
