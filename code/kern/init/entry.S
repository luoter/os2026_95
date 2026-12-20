#include <mmu.h>
#include <memlayout.h>

    .section .text,"ax",%progbits
    .globl kern_entry
kern_entry:
    # a0: hartid
    # a1: dtb physical address
    # save hartid and dtb address
    la t0, boot_hartid
    sd a0, 0(t0)
    la t0, boot_dtb
    sd a1, 0(t0)

    # t0 := 三级页表的虚拟地址
    lui     t0, %hi(boot_page_table_sv39)
    # t1 := 0xffffffff40000000 即虚实映射偏移量
    li      t1, 0xffffffffc0000000 - 0x80000000
    # t0 减去虚实映射偏移量 0xffffffff40000000，变为三级页表的物理地址
    sub     t0, t0, t1
    # t0 >>= 12，变为三级页表的物理页号
    srli    t0, t0, 12

    # t1 := 8 << 60，设置 satp 的 MODE 字段为 Sv39
    li      t1, 8 << 60
    # 将刚才计算出的预设三级页表物理页号附加到 satp 中
    or      t0, t0, t1
    # 将算出的 t0(即新的MODE|页表基址物理页号) 覆盖到 satp 中
    csrw    satp, t0
    # 使用 sfence.vma 指令刷新 TLB
    sfence.vma
    # 开启分页后先通过临时恒等映射取指，再跳到内核高地址。
    lui t0, %hi(.Lkernel_virtual)
    addi t0, t0, %lo(.Lkernel_virtual)
    jr t0
.Lkernel_virtual:
    # 切换完成，撤销临时映射，避免它随内核页表复制到各进程。
    la t0, boot_identity_pte
    sd zero, 0(t0)
    sfence.vma
    la sp, bootstacktop
    tail kern_init

.section .data
    # .align 2^12
    .align PGSHIFT
    .global bootstack
bootstack:
    .space KSTACKSIZE
    .global bootstacktop
bootstacktop:

.section .data
    # 由于我们要把这个页表放到一个页里面，因此必须 12 位对齐
    .align PGSHIFT
    .global boot_page_table_sv39
# 分配 4KiB 内存给预设的三级页表
boot_page_table_sv39:
    # 根页表第 2 项临时恒等映射 0x80000000 起的 1 GiB。
    .zero 8 * 2
boot_identity_pte:
    .quad (0x80000 << 10) | 0xcb # VRXAD，仅用于过渡取指。
    .zero 8 * (511 - 3)
    # 根页表第 511 项将同一物理范围映射到 0xffffffffc0000000。
    .quad (0x80000 << 10) | 0xcf # VRWXAD

boot_hartid:
    .quad 0
    .global boot_dtb
boot_dtb:
    .quad 0
    .global boot_hartid
