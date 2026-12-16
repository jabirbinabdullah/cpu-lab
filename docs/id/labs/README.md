<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Lembar praktikum CPU Lab untuk Sistem Mikroprosesor

Tujuh lembar praktikum, masing-masing untuk satu sesi sekitar 90 menit. Mahasiswa bekerja
berpasangan di PC laboratorium yang sudah terpasang CPU Lab. Setiap lembar menjelaskan apa yang
harus diketik, berisi tabel yang harus diisi, dan diakhiri dengan pertanyaan. Setiap nilai yang
diharapkan sudah diperiksa di DEBUG console atau model Inside the CPU pada CPU Lab (versi 0.8.0).

| Praktikum | Topik | Halaman CPU Lab |
| --- | --- | --- |
| [1](lab-01-registers.md) | Register dan DEBUG console | Debugger |
| [2](lab-02-flags.md) | Flag: carry, zero, sign, overflow, parity | Debugger |
| [3](lab-03-memory-stack.md) | Memori dan stack | Debugger |
| [4](lab-04-loops.md) | Lompatan (jump) dan perulangan (loop) | Debugger |
| [5](lab-05-cisc-risc.md) | CISC dan RISC: x86-64 dan ARM64 berdampingan | Debugger |
| [6](lab-06-file-inspector.md) | Isi sebuah file program (MZ dan PE) | File Inspector, CPU Info |
| [7](lab-07-inside-the-cpu.md) | Pipeline, eksekusi tak berurutan, prediksi percabangan, cache | Inside the CPU |

Kunci jawaban disimpan oleh dosen, di luar repositori ini, sehingga mahasiswa tidak dapat
membacanya di sini.

Saran untuk dosen:

- Praktikum 1 sampai 4 memakai perintah DEBUG, sehingga lembar kerja DEBUG.COM yang lama dapat
  dipakai berdampingan.
- `BACK` membatalkan satu langkah. Dorong mahasiswa untuk mundur selangkah dan mengamati lagi,
  bukan mengulang dari awal.
- Di DEBUG console, setiap angka ditulis dalam heksadesimal. Di kotak Source, angka dibaca sebagai
  desimal kecuali ditulis `0x1F` atau `1Fh`.
- Untuk mencetak lembar praktikum, buka di GitHub lalu gunakan fitur Print pada browser, atau
  konversikan dengan pandoc.
