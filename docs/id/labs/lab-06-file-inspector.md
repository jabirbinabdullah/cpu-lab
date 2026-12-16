<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Praktikum 6: Isi sebuah file program

**Tujuan:** menemukan header MZ dan PE pada program Windows yang sebenarnya, melihat
section-section-nya, dan mengenali jenis file dari byte-byte pertamanya.

**Sebelum mulai:** buka halaman **File Inspector**. Inspector hanya membaca file; Inspector tidak
dapat mengubah atau menjalankan file.

## Bagian A. Sebuah program Windows

Tekan **Open file** lalu buka `C:\Windows\System32\notepad.exe`.

1. Menurut **Summary**, file ini jenis apa? Apa dua byte pertamanya (lihat **Bytes**, offset 0)?
   Huruf apa yang dibentuknya dalam ASCII?
2. Di **Header**, cari field yang menyatakan lokasi awal header PE (`e_lfanew`). Berapa nilainya?
   Ketik nilai itu di **Offset** di bawah Bytes. Empat byte apa yang ada di sana?
3. Di header PE, cari field **Machine**. Program ini dibuat untuk CPU apa?
4. Isilah tabel **Sections**:

   | Nama | Awal (offset) | Ukuran | Isinya |
   | --- | --- | --- | --- |
   | | | | |
   | | | | |
   | | | | |

5. Perhatikan **Where each part starts and ends**. Apakah ada sesuatu setelah section terakhir?

## Bagian B. DOS stub

6. Buka **Strings** dan ketik `DOS` di kotak filter. Kalimat apa yang ada di hampir setiap
   program Windows? Kapan kalimat itu ditampilkan?

## Bagian C. Jenis file lain

Buka satu file dari setiap jenis berikut dari folder Anda sendiri (misalnya di Downloads atau
Pictures):

| File | Byte pertama (heks) | Sebagai teks | Jenis menurut CPU Lab | Warna entropi |
| --- | --- | --- | --- | --- |
| gambar .png | | | | |
| file .pdf | | | | |
| file .zip atau .docx | | | | |
| file .txt | | | | |

7. Mengapa file .docx dikenali sebagai ZIP?
8. File mana yang sebagian besar berwarna merah pada strip entropi? Apa kesamaan file-file itu?

## Bagian D. Prosesor Anda

Buka halaman **CPU Info**.

9. Apa prosesor PC Anda? Berapa jumlah core dan thread-nya?
10. Apakah prosesor itu mendukung AVX2? AVX-512? Apakah sandbox CPU Lab dapat menjalankannya?
