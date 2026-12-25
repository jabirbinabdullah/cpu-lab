<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Panduan pengguna CPU Lab

CPU Lab memungkinkan Anda melihat isi sebuah prosesor. Anda dapat menulis program kecil dalam
bahasa assembly x86 atau ARM, menjalankannya satu instruksi demi satu instruksi, dan mengamati
perubahan register, flag, memori, dan stack. Anda dapat membuka file apa pun dan melihat
susunannya, melihat kemampuan prosesor di PC Anda sendiri, serta mengamati cara CPU modern
menjalankan pipeline, melakukan prediksi, dan memakai cache.

Program dijalankan di dalam sandbox, yaitu CPU tersimulasi di dalam CPU Lab. Apa pun yang Anda
ketik, program itu tidak dapat mengubah file Anda atau merusak PC.

Buka CPU Lab dari menu Start. Menu di sebelah kiri berisi empat halaman, serta About dan Settings
di bagian bawah.

## Debugger

Halaman ini adalah versi modern dari DEBUG.COM. Petunjuk langkah demi langkah ada di
[Manual Pengoperasian Debugger](manual-debugger.md).

1. Pada **CPU to simulate**, pilih prosesornya: x86 16-bit (seperti DEBUG), x86 32-bit,
   x86 64-bit, ARM 32-bit, Thumb, atau ARM64. **Source** awalnya kosong; tekan **Example** untuk memuat program contoh bagi CPU yang dipilih.
2. Ketik program Anda di **Source**, satu instruksi per baris, lalu tekan **Assemble** (Ctrl+Enter).
   **Code** kemudian menampilkan setiap instruksi beserta alamat dan byte-nya.
   Di **Source**, angka dibaca sebagai desimal kecuali Anda menuliskannya sebagai heksadesimal:
   `0x1F` atau `1Fh` (bilangan heksadesimal yang diawali huruf perlu diberi 0 di depannya:
   `0FFh`). Di DEBUG console di bawahnya, setiap angka adalah heksadesimal.
3. Tekan **Step** (F10) untuk menjalankan satu instruksi. Nilai yang berubah disorot di
   **Registers**, **Flags**, **Memory**, dan **Stack**.
4. Tekan **Back** (Shift+F11) untuk membatalkan satu langkah. Anda dapat mundur sejauh yang Anda
   mau.
5. Tekan **Run** (F5) untuk menjalankan program sampai selesai, atau sampai breakpoint. Klik dua
   kali sebuah baris di **Code** untuk memasang atau menghapus breakpoint. Program yang tidak
   pernah berakhir akan berhenti sendiri setelah mencapai suatu batas.
6. **Instruction encoding** memecah instruksi berikutnya menjadi bagian-bagiannya (prefix,
   opcode, ModRM, SIB, displacement, immediate pada x86; field pada ARM), sehingga Anda dapat
   melihat cara instruksi itu dikodekan.
7. **Open** dan **Save** memuat dan menyimpan program Anda sebagai file teks `.asm`. **Reset**
   memulai ulang CPU. Menu **...** berisi dua tombol lagi. **Save session** menyimpan semuanya
   sebagai file `.cpulab`: CPU, program, register, breakpoint, dan memori yang berubah. Buka
   dengan **Open** di PC mana pun untuk melanjutkan dari titik yang sama, misalnya untuk
   membagikan latihan yang sudah disiapkan kepada mahasiswa. **Export as text** menulis isi
   layar (register, flag, kode, memori, dan stack) ke file `.txt` yang dapat ditempel ke laporan
   praktikum.
8. **Predict, then step** (tab di bawah kode) menjadikan langkah demi langkah sebagai kuis.
   Pilih register atau flag, ketik nilainya setelah instruksi berikutnya, lalu tekan **Step and
   check** (atau Enter). Nilai register ditulis heksadesimal, seperti di DEBUG: `1F`, `0x1F`,
   atau `1Fh`. Untuk flag, ketik `1` atau `0`, atau kata DEBUG seperti `ZR` dan `NZ`. CPU Lab
   menjalankan satu langkah dan memberi tahu apakah tebakan Anda benar. Tebakan yang salah
   ketik tidak menjalankan apa pun. Skor dimulai lagi saat Anda meng-assemble atau membuka
   program lain, atau saat Anda menekan **Reset score**.
9. **Explain** (tab di bawah kode) menjelaskan dengan kata-kata sederhana apa yang dilakukan
   instruksi berikutnya. Jika instruksi itu membaca atau menulis memori, tab ini menghitung
   alamatnya untuk Anda, misalnya `BX (0200) + SI (0004) + 4 = 0208`, dan menampilkan byte yang
   ada di sana. Setelah setiap **Step**, tab ini juga menjelaskan mengapa setiap flag berubah,
   lengkap dengan angkanya, misalnya mengapa CF menjadi 1 karena 255 + 1 = 256 lebih dari 255.
   Kalimat penjelasannya masih dalam bahasa Inggris. **Run**, **Back**, dan perintah DEBUG
   tidak dihitung sebagai satu langkah, jadi setelahnya bagian ini menunggu **Step** berikutnya.

Arahkan penunjuk mouse ke sebuah flag untuk melihat nama lengkap dan artinya.

### DEBUG console

Kotak **DEBUG console** di halaman Debugger menerima perintah-perintah DEBUG yang lama, sehingga
lembar kerja yang ditulis untuk DEBUG.COM tetap dapat dipakai. Angka ditulis dalam heksadesimal,
seperti di DEBUG: `FF` berarti 255.

| Perintah | Fungsi | Contoh |
| --- | --- | --- |
| `A [address]` | Assemble: ketik instruksi, lalu baris kosong untuk berhenti | `A 100` |
| `U [range]` | Unassemble (menampilkan instruksi) | `U 100 L 5` |
| `R [register]` | Menampilkan semua register, atau mengubah satu register (ketik nilai baru setelah `:`) | `R AX` |
| `T` | Trace: menjalankan satu instruksi | `T` |
| `P` | Proceed: seperti T, tetapi menjalankan satu perulangan, call, atau interrupt utuh sebagai satu langkah | `P` |
| `G [=start] [stop]` | Go: menjalankan program, bisa sampai alamat tertentu | `G 10A` |
| `BACK` | Membatalkan T, P, atau G yang terakhir | `BACK` |
| `D [range]` | Dump: menampilkan isi memori sebagai heksadesimal dan teks | `D 200 L 10` |
| `E address bytes` | Enter: memasukkan byte (atau teks dalam tanda kutip) ke memori | `E 200 48 69 'Hi'` |
| `F range bytes` | Fill: mengisi memori | `F 200 L 10 00` |
| `M range address` | Move: memindahkan (menyalin) memori | `M 200 L 4 300` |
| `C range address` | Compare: membandingkan dua blok memori | `C 200 L 4 300` |
| `S range bytes` | Search: mencari di memori | `S 100 L 100 CD 21` |
| `H a b` | Hex: penjumlahan dan pengurangan heksadesimal | `H 1234 FF` |
| `?` | Menampilkan daftar semua perintah | `?` |

Sebuah range (rentang) adalah alamat awal dan alamat akhir (`100 10F`) atau alamat awal dan
panjang (`100 L 10`).

Perbedaan dengan DEBUG.COM: `E` memerlukan byte-byte pada baris yang sama; `A` tidak menerima
`DB` atau `DW` (gunakan `E` untuk menaruh data di memori). Perintah disk dan port (`L`, `W`, `N`,
`I`, `O`) tidak tersedia, karena program berjalan di dalam sandbox. Keluaran DOS dengan `INT 21h`
(fungsi 02h dan 09h) muncul di **Program output**.

## File Inspector

1. Tekan **Open file**, atau seret (drag) sebuah file ke halaman ini. File apa pun dapat dipakai,
   berapa pun ukurannya.
2. **Summary** menyebutkan jenis file berdasarkan byte-byte pertamanya ("magic number"), misalnya
   `MZ` untuk program Windows, `%PDF` untuk PDF, atau `PK` untuk ZIP.
3. **Where each part starts and ends** menampilkan file sebagai sebuah batang: header, section,
   dan data tambahan di bagian akhir. Pilih satu bagian untuk melihat byte-byte-nya.
4. **Header** menampilkan field-field dari header MZ, PE, atau ELF beserta offset dan nilainya.
   **Sections** menampilkan bagian-bagian sebuah program (`.text` untuk kode, `.data`, `.rdata`,
   dan seterusnya).
5. **Strings** menampilkan teks yang dapat dibaca di dalam file. **Search** (Ctrl+F) mencari teks,
   atau byte seperti `4D 5A ?? 00` (`??` cocok dengan byte apa pun).
6. **Entropy** mewarnai setiap bagian file berdasarkan seberapa acak byte-byte-nya. Data yang
   dikompresi atau dienkripsi berwarna merah; teks dan kode berwarna lebih dingin.

Inspector hanya membaca file. Inspector tidak pernah mengubahnya.

## Inside the CPU

Halaman ini menampilkan model pembelajaran yang disederhanakan tentang apa yang dikerjakan CPU
modern. Model ini bukan tiruan persis dari prosesor sungguhan mana pun. Setiap tab memiliki tombol
untuk menjalankan langkah demi langkah: **Start**, **Previous cycle** (Shift+F10), **Next cycle**
(F10), **Play** (F5), dan **Show all**. **What is happening** menjelaskan setiap langkah dengan
kata-kata.

- **Pipeline:** lima tahap (IF fetch/mengambil, ID decode/mengurai, EX execute/mengeksekusi, MEM
  memory/akses memori, WB write-back/menulis kembali). Matikan **Forwarding** untuk melihat berapa
  siklus tambahan yang harus ditunggu program. Pilih **Guess branches not taken** untuk melihat
  instruksi dari jalur yang salah diambil lalu dibuang (flush).
- **Out-of-order:** program yang sama dijalankan secara tak berurutan, dengan register renaming
  (penggantian nama register) dan reorder buffer, dibandingkan dengan **Program order only**.
  Instruksi selesai tidak berurutan, tetapi selalu di-retire (di-commit) sesuai urutan program.
- **Branch prediction:** tiga predictor (always not taken, 1-bit, 2-bit counter). Lihat setiap
  tebakan, apakah tebakan itu benar, dan bagaimana predictor belajar.
- **Cache:** cache kecil berisi empat line berukuran 16 byte, direct-mapped atau 2-way. Setiap
  pembacaan memori menampilkan tag, set, dan byte-in-line-nya, serta apakah hasilnya hit atau
  miss.
- **Compare runs:** program dan daftar alamat yang sama dijalankan dengan dua kelompok
  pengaturan, ditampilkan sebagai batang berdampingan: total siklus pipeline, total siklus
  out-of-order, siklus yang hilang karena branch, dan jumlah cache hit. Lihat "More settings and
  presets" di bawah.

Di bawah **Change the program or the memory reads** Anda dapat mengetik program Anda sendiri
(dalam bahasa pembelajaran kecil yang mirip MIPS, lihat contohnya) atau daftar alamat Anda sendiri
untuk cache. Tambahkan `w` di depan alamat untuk menjadikannya penulisan (write), misalnya
`w1000`.

### More settings and presets

Buka **More settings and presets** di bawah tombol langkah untuk melihat semua pengaturan tab
yang sedang dibuka:

- **Pipeline:** forwarding, dan cara menebak branch (selalu benar, selalu not taken, atau memakai
  predictor yang dipilih di tab Branch prediction).
- **Out-of-order:** tak berurutan atau sesuai urutan program, jumlah instruksi per siklus (1
  sampai 4), ukuran reorder buffer (4 sampai 32), unit eksekusi (1 atau 2 untuk setiap jenis,
  atau sebanyak yang dibutuhkan), dan register renaming.
- **Branch prediction:** lima predictor (always not taken, always taken, 1-bit, 2-bit counter,
  gshare) dan branch target buffer. Tanpa branch target buffer, setiap tebakan "taken" yang benar
  tetap memakan 1 siklus karena tahap fetch baru tahu ke mana branch melompat.
- **Cache:** ukuran (32 sampai 256 byte), ukuran line (8 sampai 32 byte), jumlah way
  (direct-mapped, 2-way, 4-way, atau fully associative), aturan penggantian (LRU, FIFO, atau
  random), dan cara menulis (write-back atau write-through).

Dua inti siap pakai mengatur semuanya sekaligus: **Simple 5-stage RISC** (satu instruksi per
siklus, sesuai urutan program, branch ditebak not taken, cache kecil direct-mapped write-through)
dan **Modern out-of-order core** (4 instruksi per siklus, tak berurutan, predictor 2-bit dengan
branch target buffer, cache 4-way write-back).

Untuk membandingkan dua jalannya program, tekan **Keep these settings as run A**, ubah beberapa
pengaturan, lalu buka **Compare runs**. Run B selalu memakai pengaturan saat ini. **Compare the
two presets** menjadikan run A inti sederhana dan run B inti modern.

## CPU Info

Menampilkan prosesor di PC ini: namanya, jumlah core, cache, dan fitur seperti SSE4.2, AVX2, atau
AVX-512. Kolom terakhir menyatakan apakah sandbox CPU Lab dapat menjalankan setiap fitur.
(Sandbox dapat menjalankan sampai SSE4.2, AES-NI, POPCNT, dan BMI1. Instruksi AVX ditampilkan dan
dijelaskan, tetapi tidak dijalankan.)

## Settings

- **CPU to start with:** CPU yang dipilih Debugger saat CPU Lab dibuka.
- **Editor text size:** memperbesar tampilan kode untuk proyektor.
- **Presentation mode:** satu sakelar yang memperbesar semua halaman (125 sampai 200 persen) dan
  membuat teks serta garis tepinya lebih tegas, dengan latar polos, untuk proyektor. Nyalakan di
  sini, dengan **Presentation mode** di bagian bawah menu, atau dengan Ctrl+Shift+P di halaman
  mana pun. Menu yang muncul (pop-up) tetap berukuran normal. Pilihan ini diingat untuk
  pemakaian berikutnya.
- **Colours:** mengikuti pengaturan Windows, terang (light), atau gelap (dark). Tema kontras
  Windows juga didukung.

Pengaturan disimpan untuk setiap akun Windows.

## About

Halaman About menampilkan versi CPU Lab, perangkat lunak yang menjadi dasarnya, lisensinya, dan cara
menghubungi pembuatnya. Untuk melaporkan masalah atau mengusulkan ide, tekan **Report a problem or
suggest an idea**: tombol ini membuka halaman GitHub CPU Lab di browser Anda.

## Keyboard

| Tombol | Debugger | Inside the CPU |
| --- | --- | --- |
| F5 | Run | Play atau pause |
| Ctrl+Enter | Assemble | |
| F10 | Step | Next |
| Shift+F10 | | Previous |
| Shift+F11 | Back | |
| Ctrl+F | | (File Inspector: search) |
| Ctrl+Shift+P | Presentation mode nyala atau mati (semua halaman) | |

Setiap tombol dapat dicapai dengan Tab dan ditekan dengan Enter atau Space. Narrator membacakan
setiap kontrol.

## Lisensi dan kode sumber

CPU Lab adalah perangkat lunak bebas di bawah GNU General Public License, versi 2. Anda boleh
memakai, mempelajari, membagikan, dan mengubahnya. Kode sumbernya disertakan dalam
`CpuLab-<version>-source.zip` di samping installer. CPU Lab dibangun di atas Unicorn, Keystone, dan
Capstone; lihat `THIRD-PARTY-NOTICES.md`.
