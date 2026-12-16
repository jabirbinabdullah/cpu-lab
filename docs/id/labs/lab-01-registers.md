<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Praktikum 1: Register dan DEBUG console

**Tujuan:** memakai DEBUG console untuk menulis program kecil, menjalankannya satu instruksi demi
satu instruksi, dan mengamati perubahan nilai register.

**Sebelum mulai:** buka CPU Lab, masuk ke halaman **Debugger**, dan pada **CPU to simulate** pilih
**x86 16-bit**. Klik kotak **DEBUG console** di bagian bawah. Setiap angka yang Anda ketik di sana
adalah bilangan heksadesimal.

## Bagian A. Mengamati register

Ketik `R` lalu tekan Enter.

1. Tuliskan nilai awalnya:

   | AX | BX | CX | DX | SP | IP | CS |
   | --- | --- | --- | --- | --- | --- | --- |
   | | | | | | | |

2. Baris terakhir menampilkan instruksi pada CS:IP. Berapa alamatnya?

## Bagian B. Menulis program

Ketik baris-baris berikut. Tekan Enter setelah setiap baris, lalu tekan Enter pada baris kosong
di akhir.

```text
A 100
MOV AX,1234
MOV BX,5
ADD AX,BX
MOV CX,AX
NOP
```

Kemudian ketik `U 100 L 5` untuk melihat program tersebut.

3. Isilah byte setiap instruksi:

   | Alamat | Instruksi | Byte | Jumlah byte |
   | --- | --- | --- | --- |
   | 0100 | MOV AX,1234 | | |
   | | MOV BX,5 | | |
   | | ADD AX,BX | | |
   | | MOV CX,AX | | |
   | | NOP | | |

4. Perhatikan byte dari `MOV AX,1234`. Dalam urutan apa dua byte dari 1234 disimpan? Apa nama
   urutan ini?

## Bagian C. Menjalankan program langkah demi langkah

Ketik `T` (trace) sebanyak empat kali. Setiap selesai `T`, catat:

| Setelah | AX | BX | CX | IP | Baris flag |
| --- | --- | --- | --- | --- | --- |
| T ke-1 | | | | | |
| T ke-2 | | | | | |
| T ke-3 | | | | | |
| T ke-4 | | | | | |

5. Berapa besar kenaikan IP setiap langkah? Mengapa kenaikannya tidak selalu sama?
6. Bagian mana dari baris flag yang berubah setelah `ADD AX,BX`?

## Bagian D. Membatalkan dan mengubah

7. Ketik `BACK`. Register mana yang kembali ke nilai sebelumnya, dan berapa nilai IP sekarang?
8. Ketik `R AX`. Pada prompt `:` ketik `FFFF` lalu tekan Enter. Ketik `R` lagi. Berapa nilai AX
   sekarang?

## Pertanyaan

9. Mengapa `U` menampilkan `MOV BX,5` dan bukan `MOV BX,0005`?
10. Sebuah program dimulai pada offset 0100. Tuliskan dua alasan mengapa program DOS `.COM` dimulai
    di alamat tersebut.
