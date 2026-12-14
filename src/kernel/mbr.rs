// OvsbOS ORRA - Parser de MBR (Fase 11: persistencia no pendrive).
//
// Le o setor 0 do primeiro pendrive (`/dev/usbblk`) e acha a particao
// de dados ext2. Sem isso o mount leria o superbloco no offset errado:
// o ext2 espera o superbloco no byte 1024 **do FS**, e numa particao o
// FS comeca no LBA inicial da particao, nao no setor 0 do disco.
//
// Regra de seguranca (ordem do usuario, 2026-12-12): persistencia SO
// no pendrive. Este parser so le do `/dev/usbblk` — nunca de outro
// disco. Nao existe driver AHCI/SATA no kernel, entao o disco interno
// nem aparece; mesmo que um dia apareca, o mount so aceita as origens
// `/dev/vda` (QEMU) e `/dev/usbblk` (ver syscalls.rs, syscall 165).
//
// Selecao da particao:
//   - So particoes primarias do MBR (4 entradas, sem estendida/GPT —
//     GPT e extra, o MBR basta pro pendrive);
//   - Tipo `0x83` (Linux nativa); a primeira `0x83` e o fallback;
//   - Preferencia p/ a particao cujo superbloco ext2 tem o volume
//     label `OVSB-DATA` (o layout da imagem `.img` do pendrive, ver
//     docs/pendrive-boot-plano.md §3.2): se houver mais de uma 0x83
//     (ex.: a P1 de boot for ext2), o label desempata.
//   - A particao de boot (FAT32, tipo 0x0c) nunca e escolhida.
//
// Erros: -19 (ENODEV) sem pendrive ou sem particao Linux; -22
// (EINVAL) sem assinatura MBR; -5 (EIO) se a leitura do setor falhar.
// Tudo e logado na serial com o motivo (mount falho nao pode ser
// silencioso — risco P3 do plano).
//
// **Caminho do Codigo:** `src/kernel/mbr.rs`
// **Depende de:** [../drivers/xhci.rs](../drivers/xhci.rs)
//   (`usbblk_read_sectors`, `usbblk_ready`)
// **E dependencia de:** [namespaces.rs](namespaces.rs)
//   (`mount_home_dev("/dev/usbblk")`)

use alloc::vec::Vec;

/// Tipo de particao Linux nativa (ext2/ext3/ext4).
pub const PART_TYPE_LINUX: u8 = 0x83;
/// Label da particao de dados do pendrive (imagem `.img`, P2).
pub const DATA_LABEL: &[u8; 9] = b"OVSB-DATA";

/// Le u32 little-endian.
fn rd32(b: &[u8], off: usize) -> u32 {
    (b[off] as u32)
        | ((b[off + 1] as u32) << 8)
        | ((b[off + 2] as u32) << 16)
        | ((b[off + 3] as u32) << 24)
}

/// Le o setor 0 do pendrive (MBR) p/ um buffer de 512 B.
fn read_mbr_sector() -> Result<Vec<u8>, i32> {
    if !crate::drivers::xhci::usbblk_ready() {
        crate::serial_write_str("[MBR] sem pendrive (/dev/usbblk)\n");
        return Err(-19); // ENODEV
    }
    let mut buf = alloc::vec![0u8; 512];
    let r = crate::drivers::xhci::usbblk_read_sectors(0, 1, buf.as_mut_ptr());
    if r < 0 {
        crate::serial_write_str("[MBR] leitura do setor 0 falhou\n");
        return Err(r);
    }
    Ok(buf)
}

/// A particao ext2 em `part_lba` tem o volume label OVSB-DATA?
/// Le o superbloco (setores part_lba+2..3) e confere o magic ext2
/// (0xEF53 em 56) e o label (s_volume_name, offset 120, 16 bytes).
fn has_data_label(part_lba: u64) -> bool {
    let mut sb = alloc::vec![0u8; 1024];
    if crate::drivers::xhci::usbblk_read_sectors(part_lba + 2, 2, sb.as_mut_ptr()) < 0 {
        return false;
    }
    if sb[56] != 0x53 || sb[57] != 0xEF {
        return false; // nao e ext2
    }
    sb[120..129] == DATA_LABEL[..]
}

/// Acha a particao de dados no pendrive e devolve o LBA inicial
/// (setores de 512 B). Preferencia: particao 0x83 com label
/// OVSB-DATA; senao, a primeira particao 0x83.
pub fn find_data_partition() -> Result<u64, i32> {
    let mbr = read_mbr_sector()?;
    // Assinatura de boot 55AA nos bytes 510..512.
    if mbr[510] != 0x55 || mbr[511] != 0xAA {
        crate::serial_write_str("[MBR] sem assinatura 55AA — sem tabela de particoes\n");
        return Err(-22); // EINVAL
    }
    let mut first_linux: Option<u64> = None;
    for i in 0..4 {
        let o = 446 + i * 16;
        let ptype = mbr[o + 4];
        if ptype != PART_TYPE_LINUX {
            continue;
        }
        let lba = rd32(&mbr, o + 8) as u64;
        let nsec = rd32(&mbr, o + 12);
        if lba == 0 || nsec == 0 {
            continue; // entrada vazia
        }
        crate::serial_write_str("[MBR] particao Linux #");
        crate::serial_write_num(i);
        crate::serial_write_str(" lba=");
        crate::serial_write_num(lba as usize);
        crate::serial_write_str(" setores=");
        crate::serial_write_num(nsec as usize);
        crate::serial_write_str("\n");
        if first_linux.is_none() {
            first_linux = Some(lba);
        }
        if has_data_label(lba) {
            crate::serial_write_str("[MBR] OVSB-DATA em lba=");
            crate::serial_write_num(lba as usize);
            crate::serial_write_str("\n");
            return Ok(lba);
        }
    }
    match first_linux {
        Some(lba) => {
            crate::serial_write_str("[MBR] sem label OVSB-DATA, usando a primeira 0x83 (lba=");
            crate::serial_write_num(lba as usize);
            crate::serial_write_str(")\n");
            Ok(lba)
        }
        None => {
            crate::serial_write_str("[MBR] sem particao Linux (0x83) no pendrive\n");
            Err(-19) // ENODEV
        }
    }
}
