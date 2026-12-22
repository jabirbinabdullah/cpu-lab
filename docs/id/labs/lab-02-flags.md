<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Praktikum 2: Flag

**Tujuan:** mengamati kapan flag carry, zero, sign, overflow, auxiliary carry, dan parity berubah,
serta memahami perbedaan antara carry (bilangan tak bertanda/unsigned) dan overflow (bilangan
bertanda/signed).

**Sebelum mulai:** halaman Debugger, CPU **x86 16-bit**, DEBUG console.

Baris flag di DEBUG memakai dua huruf untuk setiap flag:

| Flag | Mati (0) | Menyala (1) |
| --- | --- | --- |
| Overflow | NV | OV |
| Sign | PL | NG |
| Zero | NZ | ZR |
| Auxiliary carry | NA | AC |
| Parity | PO | PE |
| Carry | NC | CY |

## Bagian A. Program

```text
A 100
MOV AL,FF
ADD AL,1
MOV AL,7F
ADD AL,1
SUB AL,81
NOP
```

(Akhiri dengan baris kosong.) Ketik `T` sebanyak lima kali. Setiap selesai `T`, catat AL (dua
digit terbawah dari AX) dan flag-nya:

| Setelah | Instruksi | AL | OV/NV | NG/PL | ZR/NZ | AC/NA | PE/PO | CY/NC |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | MOV AL,FF | | | | | | | |
| 2 | ADD AL,1 | | | | | | | |
| 3 | MOV AL,7F | | | | | | | |
| 4 | ADD AL,1 | | | | | | | |
| 5 | SUB AL,81 | | | | | | | |

## Bagian B. Tebak sebelum melangkah

Kerjakan Bagian A sekali lagi, tetapi tebak dulu. Tekan **Assemble** dengan program dari
bagian **Tambahan** di bawah, lalu buka tab **Predict, then step** di bawah kode. Sebelum setiap
langkah, pilih CF (carry), ketik yang Anda perkirakan (`CY` atau `NC`, atau `1` atau `0`), lalu
tekan **Step and check**. Ulangi dengan ZF (`ZR` atau `NZ`) dan OF (`OV` atau `NV`), dan tekan
**Reset** sebelum setiap putaran. Tulis skor Anda untuk setiap flag:

| Flag | Skor |
| --- | --- |
| CF | |
| ZF | |
| OF | |

## Pertanyaan

1. Setelah langkah 2, AL bernilai 00. Mengapa flag carry menyala? Mengapa flag zero menyala?
2. Setelah langkah 3, apakah `MOV` mengubah suatu flag? Apa yang dapat disimpulkan tentang MOV?
3. Setelah langkah 4, 7F + 1 = 80. Sebagai bilangan tak bertanda, ini adalah 127 + 1 = 128.
   Sebagai bilangan bertanda, ini adalah +127 + 1 = -128. Flag mana yang menunjukkan bahwa hasil
   bertandanya salah?
4. Setelah langkah 5, 80 - 81 = FF. Jelaskan flag carry (borrow/pinjam) dan flag sign.
5. Parity menghitung jumlah bit 1 pada byte rendah hasil operasi. Hitung bit 1 pada 80 dan pada
   FF. Apakah sesuai dengan PO dan PE?
6. Ketik `BACK` sampai IP bernilai 0104. Ubah instruksi di alamat itu sehingga `ADD AL,1`
   berikutnya menyalakan flag carry tetapi tidak menyalakan flag overflow. (Petunjuk: ketik
   `A 104`, satu instruksi baru dengan ukuran yang sama, lalu baris kosong. Kemudian ketik `T`
   dua kali.)

## Tambahan: panel-panel Debugger

Jalankan program yang sama di kotak **Source** di bagian atas (tulis `0FFh`, `7Fh`, dan `81h`,
karena kotak Source membaca angka sebagai desimal), lalu tekan **Assemble** dan **Step**. Arahkan
penunjuk mouse ke setiap flag pada panel **Flags** untuk membaca nama lengkapnya.

Setelah Anda menjawab pertanyaan, tekan **Reset**, buka tab **Explain** di bawah kode, lalu
jalankan program sekali lagi langkah demi langkah. Setelah setiap langkah, tab ini menjelaskan
mengapa setiap flag berubah, lengkap dengan angkanya (dalam bahasa Inggris). Bandingkan
alasannya dengan jawaban Anda untuk pertanyaan 1 sampai 4.
