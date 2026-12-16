<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Praktikum 5: CISC dan RISC berdampingan

**Tujuan:** menulis program kecil yang sama untuk x86-64 (CISC) dan ARM64 (RISC), lalu
membandingkan cara instruksi dikodekan (encoding) dan cara kerja flag-nya.

**Sebelum mulai:** halaman Debugger.

## Bagian A. x86-64

Pada **CPU to simulate** pilih **x86 64-bit**. Di DEBUG console ketik (akhiri dengan baris
kosong):

```text
A
mov rax, 5
mov rbx, 3
add rax, rbx
mov rcx, [rsp+8]
nop
```

Kemudian ketik `U 100000 L 5`.

| Instruksi | Byte | Ukuran |
| --- | --- | --- |
| mov rax, 5 | | |
| mov rbx, 3 | | |
| add rax, rbx | | |
| mov rcx, [rsp+8] | | |
| nop | | |
| **Total** | | |

## Bagian B. ARM64

Pilih **ARM64**. Ketik:

```text
A
mov x0, #5
mov x1, #3
add x0, x0, x1
ldr x2, [sp, #8]
nop
```

Kemudian ketik `U 100000 L 5`.

| Instruksi | Byte | Ukuran |
| --- | --- | --- |
| mov x0, #5 | | |
| mov x1, #3 | | |
| add x0, x0, x1 | | |
| ldr x2, [sp, #8] | | |
| nop | | |
| **Total** | | |

1. CPU mana yang memakai ukuran yang sama untuk setiap instruksi? CPU mana yang memakai ukuran
   berbeda-beda?
2. `add` pada ARM64 menyebut tiga register, sedangkan `add` pada x86 menyebut dua. Di mana x86
   menyimpan hasilnya?
3. `mov rcx, [rsp+8]` pada x86 membaca memori. ARM64 membutuhkan instruksi khusus untuk itu.
   Instruksi yang mana? Mengapa CPU RISC memisahkan akses memori ke dalam instruksi load dan store
   tersendiri?

## Bagian C. Pengodean instruksi

Kembali ke **x86 64-bit**, tekan **Reset**, lalu ketik di kotak **Source**:
`mov rcx, [rsp+8]`. Tekan **Assemble** dan perhatikan panel **Instruction encoding**.

4. Sebutkan setiap bagiannya (prefiks REX, opcode, ModRM, SIB, displacement) beserta byte-nya.
5. Lakukan hal yang sama untuk `ldr x2, [sp, #8]` pada ARM64. Bagaimana CPU Lab menampilkannya?
   Mengapa instruksi RISC tidak memerlukan prefiks atau byte ModRM?

## Bagian D. Flag

6. Pada x86 64-bit, assemble `mov rax, -1` dan `add rax, 1` di kotak Source, lalu jalankan
   (Step) dua kali. Flag mana saja yang menyala?
7. Pada ARM64, assemble `mov x0, #-1` dan `adds x0, x0, #1`, lalu jalankan dua kali. Flag mana
   saja (N, Z, C, V) yang menyala? Sekarang ubah `adds` menjadi `add`. Apakah flag-nya berubah?
   Apa arti huruf `s`?
