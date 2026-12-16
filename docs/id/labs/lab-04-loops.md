<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Praktikum 4: Lompatan dan perulangan

**Tujuan:** membuat perulangan (loop) dengan `LOOP`, menjalankannya langkah demi langkah, dan
membandingkan `T` (trace) dengan `P` (proceed) dan `G` (go).

**Sebelum mulai:** halaman Debugger, CPU **x86 16-bit**, DEBUG console.

## Bagian A. Perulangan penjumlahan

Program ini menjumlahkan 5 + 4 + 3 + 2 + 1 ke dalam AX:

```text
A 100
MOV CX,5
MOV AX,0
ADD AX,CX
LOOP 106
NOP
```

Ketik `U 100 L 5`.

1. Di alamat mana `ADD AX,CX` dimulai? Mengapa `LOOP` melompat ke alamat itu?
2. Tuliskan byte dari `LOOP 106`. Byte kedua menyatakan jarak lompatan, dihitung dari instruksi
   berikutnya. Apakah lompatannya ke depan atau ke belakang, dan sejauh berapa byte?

## Bagian B. Menelusuri perulangan

Ketik `T` dan isi tabel sampai instruksi berikutnya adalah `NOP`.

| Langkah | Instruksi berikutnya | AX | CX |
| --- | --- | --- | --- |
| 1 | | | |
| 2 | | | |
| 3 | | | |
| ... | | | |

3. Berapa langkah `T` yang dibutuhkan seluruh program sebelum sampai di `NOP`?
4. Apa yang dilakukan `LOOP` terhadap CX setiap kali dijalankan? Kapan `LOOP` berhenti melompat?
5. Berapa nilai AX di akhir, dalam heksadesimal dan dalam desimal?

## Bagian C. Proceed dan go

Ketik `BACK` sampai IP kembali bernilai 0100 (atau tekan **Reset** lalu assemble lagi).

6. Ketik `P` sebanyak empat kali. `P` yang ke berapa menjalankan seluruh perulangan dalam satu
   langkah? Berapa nilai AX dan CX setelahnya?
7. Reset lagi. Ketik `G 10A`. Apa yang dilakukan oleh `G 10A`?

## Bagian D. Mengubah program

8. Ubah program agar menjumlahkan 10 + 9 + ... + 1 (desimal). Instruksi mana yang Anda ubah, dan
   menjadi apa? Berapa nilai AX di akhir?
9. Ganti `LOOP 106` dengan dua instruksi yang melakukan pekerjaan yang sama, memakai `DEC CX` dan
   `JNZ`. Apakah versi Anda lebih panjang atau lebih pendek dalam jumlah byte?
