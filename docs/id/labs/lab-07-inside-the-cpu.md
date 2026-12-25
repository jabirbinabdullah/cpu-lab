<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Praktikum 7: Inside the CPU (di dalam CPU)

**Tujuan:** melihat bagaimana pipeline, eksekusi tak berurutan (out-of-order execution), prediksi
percabangan (branch prediction), dan cache membuat CPU lebih cepat, dengan memakai model
pembelajaran di CPU Lab.

**Sebelum mulai:** buka halaman **Inside the CPU**. Setiap tab memakai program contoh yang sama:
program itu memuat dua bilangan dari memori, menjumlahkan dan mengalikan, lalu menjalankan
perulangan sebanyak empat kali. Tekan **Example program** jika Anda telah mengubahnya. Model ini
disederhanakan dan bukan tiruan persis dari prosesor sungguhan.

## Bagian A. Pipeline

1. Pada tab **Pipeline**, tekan **Next cycle** (F10) beberapa kali. Sebutkan kelima tahapnya
   (stage).
2. Tekan **Show all**. Berapa siklus yang dibutuhkan seluruh program, dan berapa siklus stall
   (siklus tunda)?
3. Matikan **Forwarding** lalu tekan **Show all**. Berapa siklus dan siklus stall sekarang?
4. Cari `add r1, r1, r3` yang tepat berada setelah `lw r1, 0(r2)`. Mengapa instruksi itu tetap
   harus menunggu meskipun forwarding aktif?
5. Aktifkan forwarding lagi lalu pilih **Guess branches not taken**. Berapa siklus yang hilang
   karena tebakan yang salah? Instruksi mana yang dicoret, dan mengapa?

| Pengaturan | Total siklus | Siklus stall | Siklus hilang karena tebakan salah |
| --- | --- | --- | --- |
| Forwarding aktif, setiap cabang ditebak benar | | | |
| Forwarding mati, setiap cabang ditebak benar | | | |
| Forwarding aktif, tebak not taken | | | |

## Bagian B. Out-of-order

6. Pada tab **Out-of-order**, tekan **Show all** dengan pilihan **Out of order**, lalu dengan
   **Program order only**. Isilah:

   | Mode | Siklus | Instruksi per siklus |
   | --- | --- | --- |
   | Out of order | | |
   | Program order only | | |

7. Instruksi selesai tidak berurutan. Dalam urutan apa instruksi-instruksi itu di-retire
   (di-commit)? Mengapa harus dalam urutan itu?
8. Apa yang ditampilkan kolom **renamed**? Mengapa penggantian nama register (register renaming)
   membantu?

## Bagian C. Prediksi percabangan

9. Pada tab **Branch prediction**, jalankan setiap predictor langkah demi langkah sampai selesai:

   | Predictor | Benar | Salah | Siklus hilang |
   | --- | --- | --- | --- |
   | Always not taken | | | |
   | 1-bit | | | |
   | 2-bit counter | | | |

10. Ubah perulangan agar berjalan 10 kali: di bawah **Change the program**, ubah
    `addi r5, r0, 4` menjadi `addi r5, r0, 10` lalu tekan **Use this program**. Isi tabel itu
    lagi. Predictor mana yang hasilnya paling buruk pada perulangan yang lebih panjang, dan
    mengapa?
11. Pada program ini, predictor 1-bit dan 2-bit memberi hasil yang sama. Gambarkan sebuah program
    yang membuat 2-bit counter lebih unggul.

## Bagian D. Cache

12. Pada tab **Cache**, jalankan langkah demi langkah sembilan pembacaan contoh dengan
    **Direct-mapped**. Tuliskan hit atau miss untuk masing-masing:

    | Pembacaan | 1000 | 1004 | 1008 | 100C | 1010 | 1040 | 1000 | 1044 | 1004 |
    | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
    | Direct-mapped | | | | | | | | | |
    | 2-way | | | | | | | | | |

13. Berapa hit rate masing-masing? Mengapa pembacaan 1000 yang kedua kalinya menjadi miss pada
    direct-mapped?
14. Untuk pembacaan 1040, tuliskan tag, set, dan byte-in-line-nya. Bagaimana ketiganya dipotong
    dari alamat tersebut?

## Bagian E. Pengaturan, preset, dan perbandingan (sejak CPU Lab 1.2)

Tekan dulu **Example program** dan **Example reads**. Lalu buka **More settings and presets** di
bawah tombol langkah.

15. Tekan **Compare the two presets**. CPU Lab membuka tab **Compare runs**. Isilah:

    | Ukuran | Simple 5-stage RISC (run A) | Modern out-of-order core (run B) |
    | --- | --- | --- |
    | Pipeline: total cycles | | |
    | Out of order: total cycles | | |
    | Branch prediction: cycles lost | | |
    | Cache: hits | | |

16. Tekan **Modern out-of-order core**, lalu **Keep these settings as run A**. Pada tab
    **Out-of-order**, ubah **Instructions per cycle** menjadi 1. Buka **Compare runs**. Berapa
    siklus tambahan yang dibutuhkan run B? Kembalikan ke 4, lalu atur **Execution units** menjadi
    **1 of each kind**. Instruksi mana saja yang sekarang harus menunggu unit yang kosong?
17. Pada tab **Branch prediction**, pilih **2-bit counter** lalu atur **Branch target buffer**
    menjadi **None**, kemudian **16 entries**. Catat siklus yang hilang pada masing-masing.
    Mengapa tebakan "taken" yang benar tetap memakan satu siklus jika tidak ada branch target
    buffer?
18. Pada tab **Cache**, atur **Ways** menjadi **Fully associative**. Berapa jumlah hit sekarang,
    dan mengapa? Lalu ketik daftar alamat `w1000 1004 w1040 1000` dan tekan **Use these reads**.
    Bandingkan **Write-back** dan **Write-through**: berapa line yang ditulis kembali (written
    back) pada masing-masing, dan apa yang terjadi saat write miss?
