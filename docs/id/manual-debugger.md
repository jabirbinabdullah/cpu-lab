<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Manual Pengoperasian: Debugger CPU Lab

Manual ini menjelaskan halaman **Debugger** langkah demi langkah. Ringkasan seluruh aplikasi ada di
[user-guide.md](user-guide.md). Nama tombol dan tab ditulis dalam bahasa Inggris, sama seperti di
aplikasi. Semua program berjalan di dalam sandbox, sehingga tidak dapat merusak komputer Anda.

## 1. Mengenal layar

| Bagian | Isinya |
| --- | --- |
| Baris atas | Pilihan CPU, **Assemble**, **Step**, **Back**, **Run**, **Reset**, **Breakpoint**, **Open**, **Save** |
| **Source** (kiri) | Tempat mengetik program. Awalnya kosong; tombol **Example** ada di atasnya |
| **Code** (tengah) | Instruksi yang sudah dirakit, dengan alamat dan byte-nya. Panah menandai instruksi berikutnya |
| **Registers** dan **Flags** (kanan) | Nilai yang baru berubah disorot |
| Tab bawah | **Memory**, **Stack**, **Instruction encoding**, **DEBUG console**, **Program output** |
| Baris status (paling bawah) | Apa yang baru saja terjadi |

Pada jendela kecil, sebagian tombol pindah ke menu "..." di ujung baris atas. Tombol pintasnya tetap
bekerja.

## 2. Dua cara menulis program

| | **Source** | **DEBUG console**, perintah `A` |
| --- | --- | --- |
| Cocok untuk | Menulis program yang akan disimpan | Latihan gaya DEBUG.COM |
| Angka | Desimal; heksadesimal ditulis `0x200` atau `200h` | Selalu heksadesimal |
| Label | Bisa | Tidak bisa |
| Disimpan dengan | **Save** | **Copy to Source**, lalu **Save** |

Perhatikan angkanya: `200` di **Source** berarti dua ratus, sedangkan `200` di console berarti 200
heksadesimal (512).

## 3. Latihan A: program dari Source

1. Pilih **x86-16** pada pilihan CPU.
2. Ketik di **Source**:

   ```asm
   mov dx, pesan
   mov ah, 9
   int 0x21
   int 0x20
   pesan:
       .ascii "Halo!$"
   ```

3. Tekan **Ctrl+Enter** (tombol **Assemble**). **Code** menampilkan instruksinya.
4. Tekan **Step** (F10) satu kali. `DX` di **Registers** berubah.
5. Tekan **Back** (Shift+F11) untuk membatalkan langkah itu, lalu **Run** (F5). Tab
   **Program output** menampilkan `Halo!`.
6. Tekan **Save** (Ctrl+S) dan beri nama, misalnya `halo.asm`.
7. **Reset** (Ctrl+Shift+F5) mengulang program dari awal.

## 4. Latihan B: program dari DEBUG console

Pilih **x86-16**, buka tab **DEBUG console**. Penanda di sebelah kiri kotak perintah menunjukkan apa
yang sedang ditunggu:

| Penanda | Artinya |
| --- | --- |
| `-` | Menunggu perintah |
| alamat, misalnya `075A:0100` | Mode `A`: menunggu satu instruksi |
| `:` | Menunggu nilai baru register (setelah `R AX`) |

### Mengetik program

Ketik baris berikut satu per satu, masing-masing diakhiri **Enter**:

```text
A 100
MOV DX,200
MOV AH,9
INT 21
INT 20
```

### Mengakhiri mode `A`

**Tekan Enter pada baris kosong** (jangan ketik apa pun, langsung Enter). Penanda kembali menjadi
`-`. Ctrl+F6 dan Ctrl+Z tidak dipakai.

### Memasukkan data

Teks untuk dicetak diletakkan di alamat `200`. Tanda `$` menandai akhir teks:

```text
E 200 "Halo!$"
D 200 L6
```

`D` menampilkan `48 61 6C 6F 21 24` dan `Halo!$`.

### Menyimpan program

Lakukan **sebelum** menekan **Reset**, karena **Reset** menghapus semua yang diketik di console.

1. Tekan **Copy to Source**. Program dan datanya ditulis ke **Source**. Jika **Source** sudah berisi,
   aplikasi bertanya dulu sebelum menggantinya.
2. Tekan **Ctrl+Enter**. Sekarang program berasal dari **Source**, sehingga **Reset** tidak
   menghapusnya lagi.
3. Tekan **Save** (Ctrl+S).

Hasil salinan memakai angka `0x...`, dan ruang kosong antara kode dan data ditulis sebagai satu
baris `.fill`. Komentar dan nama label tidak dapat dikembalikan. Kode harus dimulai di alamat `100`.

### Memeriksa dan menjalankan

| Ketik | Yang terjadi |
| --- | --- |
| `U 100 L8` | Menampilkan empat instruksi Anda |
| `R` | Menampilkan semua register |
| `T` | Menjalankan satu instruksi |
| `G` | Menjalankan sampai selesai; `Halo!` dicetak, lalu `Program terminated normally` |

Setelah program selesai, `T` dan `G` menolak dengan pesan *The program has ended*. Tekan **Reset**
untuk mengulang (lihat peringatan di atas).

## 5. Menelusuri program

- **Step** (F10 atau F11) menjalankan satu instruksi; **Back** (Shift+F11) membatalkannya.
- **Breakpoint:** pilih satu baris di **Code**, tekan F9, atau klik dua kali baris itu. **Run** akan
  berhenti di sana.
- **Memory:** ketik alamat (heksadesimal) lalu tekan **Show**.
- **Stack:** menunjukkan hasil `push` dan `pop`.
- **Instruction encoding:** menguraikan byte instruksi berikutnya.
- Program yang tidak pernah berakhir berhenti sendiri setelah 1.000.000 instruksi. Cetakan teks
  dibatasi 1024 KB.

## 6. Membuka, contoh, dan CPU lain

- **Example** memuat program contoh untuk CPU yang dipilih.
- **Open** (Ctrl+O) membuka file `.asm`, sesi `.cpulab`, atau program `.COM`. Sesi `.cpulab`
  (dari **Save session** di menu **...**) mengembalikan CPU, program, register, breakpoint, dan
  memori; **Back** tidak dapat mundur melewati titik itu. Untuk `.COM`, **Source** hanya berisi
  dua baris komentar, dan instruksinya tampil di panel **Code**. **Copy to Source** (di tab
  **DEBUG console**) dapat menuliskannya sebagai teks; aplikasi bertanya dulu sebelum menggantinya.
- Mengganti CPU mengosongkan **Source** dan memori. Simpan dulu pekerjaan Anda.

## 7. Daftar perintah console

| Perintah | Fungsi | Contoh |
| --- | --- | --- |
| `A [alamat]` | Mengetik instruksi; baris kosong untuk berhenti | `A 100` |
| `U [rentang]` | Menampilkan instruksi | `U 100 L8` |
| `R [register]` | Melihat atau mengubah register | `R AX` |
| `T [jumlah]` | Jalankan satu (atau beberapa) instruksi | `T 3` |
| `P` | Seperti `T`, tetapi `CALL`, `INT` dan `LOOP` dijalankan sampai selesai | `P` |
| `G [=awal] [henti]` | Jalankan | `G =100 105` |
| `BACK` | Membatalkan `T`, `P` atau `G` terakhir | `BACK` |
| `D [rentang]` | Menampilkan memori | `D 200 L10` |
| `E alamat isi` | Memasukkan byte atau teks | `E 200 48 69 "!"` |
| `F rentang isi` | Mengisi memori | `F 200 L10 00` |
| `M rentang alamat` | Menyalin memori | `M 200 L4 300` |
| `C rentang alamat` | Membandingkan memori | `C 200 L4 300` |
| `S rentang isi` | Mencari di memori | `S 100 L100 CD 21` |
| `H a b` | Jumlah dan selisih heksadesimal | `H 5 3` |
| `?` | Daftar perintah | `?` |

*Rentang* ditulis sebagai `awal akhir` atau `awal L panjang`. Perintah `N`, `L`, `W` (file) dan `I`,
`O` (port) tidak tersedia; gunakan **Open** dan **Save**.

## 8. Jika ada masalah

| Gejala | Penyebab dan jalan keluar |
| --- | --- |
| Perintah console dianggap instruksi | Anda masih di mode `A`. Tekan Enter pada baris kosong |
| `Unknown command` | Ketik `?` untuk melihat daftar |
| *No program yet* | Belum ada program. Ketik di **Source** lalu Ctrl+Enter, atau tekan **Example** |
| *The source could not be assembled* | Ada baris yang salah; pesannya menunjukkan masalahnya |
| Angka tidak sesuai harapan | Di **Source** angka desimal, di console heksadesimal |
| Kode yang diketik dengan `A` hilang | **Reset**, **Assemble**, atau ganti CPU menghapusnya. Pakai **Copy to Source** lebih dulu |
