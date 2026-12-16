<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Praktikum 3: Memori dan stack

**Tujuan:** menulis byte dan teks ke memori, membacanya kembali, dan mengamati bagaimana PUSH dan
POP menggeser stack pointer (penunjuk tumpukan).

**Sebelum mulai:** halaman Debugger, CPU **x86 16-bit**, DEBUG console.

## Bagian A. Memori

Ketik baris-baris berikut:

```text
F 200 L 10 00
E 200 48 65 6C 6C 6F
D 200 L 10
```

1. Apa yang dilakukan oleh `F 200 L 10 00`?
2. Teks apa yang ditampilkan `D` di sebelah kanan? Cari 48, 65, 6C, dan 6F di tabel ASCII.
3. Ketik `E 205 '!'` lalu `D 200 L 10` lagi. Apa yang berubah?
4. Ketik `M 200 L 6 300`, lalu `C 200 L 6 300`. Apa yang dicetak `C` jika kedua blok memori sama?
   Ketik `E 301 00` lalu `C 200 L 6 300` lagi. Apa yang dicetak sekarang?

## Bagian B. Stack

```text
A 100
MOV AX,1234
MOV BX,ABCD
PUSH AX
PUSH BX
POP AX
POP BX
NOP
```

Ketik `T` sebanyak enam kali. Setiap selesai `T`, catat:

| Setelah | Instruksi | AX | BX | SP |
| --- | --- | --- | --- | --- |
| 1 | MOV AX,1234 | | | |
| 2 | MOV BX,ABCD | | | |
| 3 | PUSH AX | | | |
| 4 | PUSH BX | | | |
| 5 | POP AX | | | |
| 6 | POP BX | | | |

5. Setelah langkah 3, ketik `D FFF0 L 10`. Di alamat mana 1234 berada, dan dalam urutan byte apa?
6. Berapa besar perubahan SP pada setiap PUSH dan setiap POP? Mengapa sebesar itu?
7. Di akhir program, nilai AX dan BX bertukar. Jelaskan mengapa, dengan memakai istilah
   "last in, first out" (LIFO, masuk terakhir keluar pertama).
8. Perhatikan panel **Stack** di halaman Debugger selama Anda menjalankan langkah demi langkah.
   Bagaimana panel itu menunjukkan puncak stack (top of stack)?
