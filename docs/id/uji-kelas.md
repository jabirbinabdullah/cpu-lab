<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Alat Bantu Uji Kelas: CPU Lab 1.0.0

Dokumen ini untuk satu kelas yang menguji CPU Lab 1.0.0 dalam satu sesi. Langkah rinci setiap uji ada di
[06-manual-tests.md](../06-manual-tests.md) (bahasa Inggris). Untuk Debugger, ada juga
[manual-debugger.md](manual-debugger.md) (Indonesia) dan
[testing/debugger-checklist.md](../testing/debugger-checklist.md) (langkah per uji).

Tujuan: mencari kesalahan sebelum dipakai di kelas, dan mencatat hasilnya dengan jujur. Hasil yang
**Fail** itu berharga; jangan disembunyikan. **Not built** artinya fiturnya memang belum ada.

## 1. Persiapan (dosen)

1. Bagi kelas menjadi 8 kelompok (bagian 3). Jika jumlah kelompok berbeda, gabungkan atau pecah
   baris tabelnya; yang penting setiap uji punya satu pemilik.
2. Siapkan PC lab atau mesin virtual (VM) untuk Kelompok 8, dan satu PC untuk tiap kelompok lain.
3. Pastikan ada akses internet untuk mengunduh rilis. Rilis: https://github.com/jabirbinabdullah/cpu-lab/releases/tag/v1.0.0
4. Siapkan folder bersama (atau Google Drive kelas) untuk lembar hasil dan tangkapan layar.

## 2. Persiapan (setiap kelompok)

1. Unduh **`CpuLab-1.0.0-x64.zip`** dari halaman rilis di atas (sekitar 61 MB). Jangan memakai berkas dari teman.
2. **Periksa keutuhan berkas.** Di PowerShell, di folder unduhan:

   ```powershell
   Get-FileHash .\CpuLab-1.0.0-x64.zip -Algorithm SHA256
   ```

   Hasilnya harus sama dengan:

   ```
   6BD2549BC9B84A880DDBD72BF5BE10EDE919D80BD17F2B083E804F797C2225A6
   ```

   Ukuran berkas harus 64.420.253 byte. Jika berbeda, unduh ulang dan beri tahu dosen.
3. **Ekstrak** zip (klik kanan, Extract All), lalu pasang mengikuti `README.txt` di dalamnya:
   buka PowerShell **sebagai administrator**, masuk ke folder hasil ekstrak, jalankan
   `powershell -ExecutionPolicy Bypass -File .\Install-CpuLab.ps1`.
4. Buka **About** dan catat versinya (harus 1.0.0). Catat juga tipe PC dan versi Windows (Settings > System > About).

> **Peringatan.** Skrip instalasi menaruh sertifikat "CPU Lab Classroom" di PC dan **sertifikat itu tidak
> dihapus** oleh `-Uninstall`. Sertifikat ini hanya memuat kunci publik dan tidak berbahaya, tetapi sebaiknya
> pemasangan dilakukan di **PC lab atau VM**, bukan laptop pribadi. Pemasangan memerlukan hak administrator.

## 3. Pembagian tugas

Setiap kelompok mengerjakan uji miliknya, lalu **diperiksa silang** oleh kelompok berikutnya (Kelompok 8 diperiksa
Kelompok 1). Pemeriksa silang mengulang uji yang berstatus **Fail** atau meragukan, ditambah dua uji **Pass**
yang dipilih acak. Dengan begitu satu orang yang salah baca tidak langsung menjadi hasil resmi.

| Kelompok | Bagian | Uji | Diperiksa silang oleh |
|---|---|---|---|
| 1 | Debugger A: konsol dan dasar | M1, M2, M3, M4, M5 | Kelompok 2 |
| 2 | Debugger B: langkah, tumpukan, batas | M6, M7, M8, M9, M10, M11, M30, M34 | Kelompok 3 |
| 3 | File Inspector | M12, M13, M14, M15, M16, M31, M32 | Kelompok 4 |
| 4 | CPU Info, About, Settings | M17, M35, M25 | Kelompok 5 |
| 5 | Inside the CPU A | M18, M19, M20, M21 | Kelompok 6 |
| 6 | Inside the CPU B | M22, M23, M24 | Kelompok 7 |
| 7 | Aksesibilitas dan jendela | M26, M27, M33 | Kelompok 8 |
| 8 | Installer (PC lab atau VM) | M36, M37, M38, M39, M40, M41, M42, M28, M29 | Kelompok 1 |

Catatan untuk dosen:

- **M30** (kecepatan) dan **M25** (proyektor) dinilai dengan mata; tulis kesan dan jenis PC-nya.
- **M40** butuh dua versi. Hanya ada 1.0.0, jadi tulis **Not built** bila tidak ada versi kedua.
- **M42** butuh PC yang belum mempercayai sertifikat; gunakan PC atau VM yang belum pernah dipasangi CPU Lab.
- Uji Debugger **M1 sampai M11, M30 dan M34** sudah dijalankan otomatis pada build lama (Desember 2026).
  Uji ini tetap perlu dijalankan manusia pada build 1.0.0.

## 4. Bahan bantu untuk uji tertentu

**M14, berkas rusak.** Di PowerShell:

```powershell
[IO.File]::WriteAllBytes("$HOME\Desktop\rusak.exe", ([IO.File]::ReadAllBytes("C:\Windows\System32\notepad.exe")[0..99]))
Set-Content "$HOME\Desktop\teks.exe" "ini bukan program"
```

**M15, berkas 1 GB** (isinya nol, cukup untuk uji kecepatan buka). Di PowerShell **sebagai administrator**, atau
di folder yang boleh ditulis:

```powershell
fsutil file createnew "$HOME\Desktop\besar.bin" 1073741824
```

Hapus berkas ini setelah selesai.

**M31, berkas sekitar 100 MB:** `fsutil file createnew "$HOME\Desktop\sedang.bin" 104857600`, atau pakai pemasang aplikasi yang ada.

**M5 dan konsol DEBUG:** angka di konsol selalu heksadesimal. Baris kosong berarti tekan Enter tanpa mengetik.

## 5. Lembar hasil kelompok

Salin tabel ini untuk kelompok Anda, isi uji milik kelompok (bagian 3). Tulis **Pass**, **Fail** atau **Not built**.
Untuk **Fail**, tulis apa yang terlihat dan lampirkan tangkapan layar (Windows + Shift + S).

```
Kelompok     : ...        Anggota: ...
Tanggal      : ...        Versi di About: ...
PC / Windows : ...
```

| ID | Hasil | Yang terlihat (wajib bila Fail) | ID bug | Foto |
|---|---|---|---|---|
| M.. | | | | |

## 6. Laporan bug

Satu bug, satu laporan. Beri nomor `B-01`, `B-02`, dan seterusnya per kelompok (misal `K3-B-01`). Gunakan format ini,
atau tempel ke https://github.com/jabirbinabdullah/cpu-lab/issues (perlu akun GitHub):

```
Judul        : (satu kalimat, apa yang salah)
Uji         : M..
Versi       : 1.0.0 (dari About)     PC / Windows : ...
Langkah     : 1. ...  2. ...  3. ...
Seharusnya  : ...
Yang terjadi: ...
Sering?     : selalu / kadang (berapa kali dari berapa percobaan)
Foto        : (nama berkas)
```

Tips: coba ulang bug sekali lagi setelah menutup dan membuka kembali CPU Lab. Bug yang bisa diulang lebih mudah diperbaiki.
Jangan menulis kata sandi, nama pengguna Windows, atau data pribadi pada tangkapan layar.

## 7. Rekap kelas (untuk dosen)

Isi tabel ini dari lembar semua kelompok. Hasil resmi satu uji adalah hasil pemilik; jika pemeriksa silang berbeda,
ulang uji itu bersama, dan tulis hasil akhirnya serta catatannya.

| ID | Uji (ringkas) | Kel. | Hasil kelompok | Hasil periksa silang | Hasil akhir | Bug |
|---|---|---|---|---|---|---|
| M1 | Konsol DEBUG: `A 100`, `MOV AX,1234`, `D 100 L3`, `T` (x86 16-bit). | 1 | | | | |
| M2 | x86 64-bit: `mov rax,-1`, `mov rbx,1`, `add rax,rbx`; periksa RAX, ZF, CF dan tooltip ZF. | 1 | | | | |
| M3 | ARM64: `mov x1,#1`, `mov x2,#-1`, `adds x0,x1,x2`; periksa X0 dan flag Z, C. | 1 | | | | |
| M4 | x86 32-bit: `mov eax,[esp+8]`; periksa 4 bagian di Instruction encoding. | 1 | | | | |
| M5 | Perintah lama DEBUG: `R`, `R AX`, `D 100`, `E 200 "Hi" 0`, `A`, `U`, `T`, `G`, `?`. Petunjuk di kotak terbaca penuh. | 1 | | | | |
| M6 | Step 3 kali, lalu Back 3 kali: register dan memori kembali. | 2 | | | | |
| M7 | `push ax`, `push bx`, `pop cx`: panel Stack dan SP. | 2 | | | | |
| M8 | `x: jmp x` lalu Run (F5): berhenti sendiri, jendela tetap bisa dipakai. | 2 | | | | |
| M9 | Ketik baris yang diawali `+`, `[` atau `?`, atau karakter aneh, lalu Ctrl+Enter: pesan galat jelas, tidak macet. | 2 | | | | |
| M10 | Tiap CPU: tombol Example, Save `test.asm`, Reset, Open: isinya sama. | 2 | | | | |
| M11 | Klik ganda baris kode, Run: berhenti di baris itu; klik ganda lagi menghapusnya. | 2 | | | | |
| M12 | Buka `C:\Windows\System32\notepad.exe`: MZ di offset 0, offset PE, daftar section. | 3 | | | | |
| M13 | Cari `Hello`, lalu `4D 5A ?? 00`: semua kecocokan tampil dengan offset. | 3 | | | | |
| M14 | Buka berkas rusak (exe dipotong 100 byte, teks diberi nama `.exe`): pesan jelas, tidak crash. | 3 | | | | |
| M15 | Buka berkas 1 GB atau lebih: terbuka kurang dari 2 detik, bisa Next/Previous page. | 3 | | | | |
| M16 | Buka PNG, ZIP, PDF: format dikenali; strip entropi merah untuk ZIP dan PNG. | 3 | | | | |
| M17 | Halaman CPU Info: nama prosesor, inti, cache, AVX2 Ya/Tidak sesuai spesifikasi PC. | 4 | | | | |
| M18 | Pipeline: Forwarding on/off, Show all: tunggu 1 siklus (on) vs lebih dari 1 (off). | 5 | | | | |
| M19 | Pipeline: Guess branches not taken: instruksi jalur salah dicoret dan dibuang. | 5 | | | | |
| M20 | Branch prediction: 2-bit counter sampai akhir: paling banyak 2 tebakan salah. | 5 | | | | |
| M21 | Cache: 16 pembacaan memori, Use these reads, Show all: 4 miss dan 12 hit. | 5 | | | | |
| M22 | Out-of-order vs Program order only: OoO lebih sedikit siklus, Retire tetap berurutan. | 6 | | | | |
| M23 | Play (F5), jeda, Shift+F10 dan F10: satu siklus per langkah, bisa mundur dan maju. | 6 | | | | |
| M24 | Program rusak (`beq r1`), Use this program: pesan di bilah kuning, program lama tetap. | 6 | | | | |
| M25 | Layar proyektor atau skala 150%: Editor text size 24, tiap pilihan Colours, lalu high contrast. | 4 | | | | |
| M26 | Tanpa mouse: Tab, Shift+Tab, panah, Enter, Space, F5, Ctrl+Enter, F10, Shift+F11 di semua halaman. | 7 | | | | |
| M27 | Narrator (Ctrl+Win+Enter): nama kontrol, nilai register baru, teks "What is happening" dibacakan. | 7 | | | | |
| M28 | Akun siswa tanpa hak admin dan tanpa internet: CPU Lab terbuka dan semua halaman jalan. | 8 | | | | |
| M29 | Windows 10 versi 1809 atau lebih baru: aplikasi terbuka dan semua halaman jalan. | 8 | | | | |
| M30 | Tahan F10 beberapa detik: semua panel mengikuti, tanpa lag terlihat. | 2 | | | | |
| M31 | Buka berkas sekitar 100 MB sambil menggeser jendela: tetap responsif, ada "Opening...". | 3 | | | | |
| M32 | Di File Inspector tekan Ctrl+F: tab Search terbuka, kotak cari punya fokus. | 3 | | | | |
| M33 | Nyalakan lalu matikan tema high contrast: tombol minimise, maximise, close tetap terlihat. | 7 | | | | |
| M34 | Program yang mencetak terus (INT 21h AH=02), Run berkali-kali: berhenti dengan pesan batas 1024 KB, aplikasi tetap hidup. | 2 | | | | |
| M35 | About: versi, kredit penulis (Adkhan Sholeh), dua tautan kontak, dua bagian "Read". Folder rilis berisi LICENSE, THIRD-PARTY-NOTICES.md, zip sumber. | 4 | | | | |
| M36 | Salin folder installer TANPA `Dependencies`, jalankan skrip sebagai admin: berhenti dengan pesan jelas. | 8 | | | | |
| M37 | Folder lengkap, jaringan dicabut: terpasang tanpa internet, skrip menulis selesai. | 8 | | | | |
| M38 | CPU Lab ada di menu Start akun admin dan akun standar, jalan tanpa permintaan apa pun. | 8 | | | | |
| M39 | Jalankan skrip tanpa hak admin: langsung berhenti dengan pesan "Run as administrator". | 8 | | | | |
| M40 | Pasang versi yang lebih baru di atas yang lama: terganti, pengaturan tetap. (Perlu dua versi; jika tidak ada, tulis Not built.) | 8 | | | | |
| M41 | Skrip dengan `-Uninstall`: CPU Lab hilang dari semua akun. | 8 | | | | |
| M42 | Klik ganda `.msix` di PC yang belum mempercayai sertifikat: Windows menolak dan menyebut penerbit tidak tepercaya. | 8 | | | | |

Setelah rekap selesai, hitung jumlah **Pass**, **Fail** dan **Not built**, lalu masukkan satu baris ke tabel Results di
[06-manual-tests.md](../06-manual-tests.md), bagian 8: tanggal, penguji ("kelas ..., dosen ..."), PC dan Windows,
ketiga jumlah, dan catatan. Uji yang tidak dikerjakan ditulis sebagai belum diuji. **Jangan menulis Pass untuk uji
yang tidak dijalankan.**

Bug yang ditemukan dibuat sebagai *issue* di GitHub, satu per bug, dan nomor issue ditulis di kolom Bug.
