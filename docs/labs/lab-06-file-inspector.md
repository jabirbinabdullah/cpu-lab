<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Lab 6: What is inside a program file

**Goal:** find the MZ and PE headers in a real Windows program, see its sections, and recognise
file types by their first bytes.

**Before you start:** open **File Inspector**. The Inspector only reads files; it cannot change
or run them.

## Part A. A Windows program

Press **Open file** and open `C:\Windows\System32\notepad.exe`.

1. What does **Summary** say the file is? What are the first two bytes (look at **Bytes**,
   offset 0)? What do they spell in ASCII?
2. In **Header**, find the field that says where the PE header starts (`e_lfanew`). What is its
   value? Type that value in **Offset** under Bytes. What four bytes are there?
3. In the PE header, find the **Machine** field. Which CPU is this program for?
4. Fill in **Sections**:

   | Name | Start (offset) | Size | What it holds |
   | --- | --- | --- | --- |
   | | | | |
   | | | | |
   | | | | |

5. Look at **Where each part starts and ends**. Is there anything after the last section?

## Part B. The DOS stub

6. Open **Strings** and type `DOS` in the filter. What sentence is in almost every Windows
   program? When is it shown?

## Part C. Other file types

Open one file of each kind from your own folders (for example in Downloads or Pictures):

| File | First bytes (hex) | As text | Type named by CPU Lab | Entropy colour |
| --- | --- | --- | --- | --- |
| a .png picture | | | | |
| a .pdf | | | | |
| a .zip or .docx | | | | |
| a .txt | | | | |

7. Why is a .docx file found to be a ZIP?
8. Which files are mostly red in the entropy strip? What do they have in common?

## Part D. Your processor

Open **CPU Info**.

9. What is your PC's processor? How many cores and threads?
10. Does it support AVX2? AVX-512? Can CPU Lab's sandbox run them?
