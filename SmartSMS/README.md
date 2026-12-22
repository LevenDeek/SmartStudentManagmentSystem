# Smart Student Management System

## Structure
    SmartSMS/asm/SMS.ASM   8086 program (compile to SMS.COM here)
    SmartSMS/gui/main.cpp  Win32 C++ desktop GUI
    SmartSMS/asm/STUDENTS.DAT   created on first run

## How integration works
EMU8086 assembly is a DOS program, not a Windows GUI program. The GUI writes
`REQ.DAT` (command A, U or D + one record), starts `SMS.COM` inside DOSBox,
and the program updates `STUDENTS.DAT` and writes a status to `RES.DAT`.
Without `REQ.DAT`, the same program shows a text menu, so you can demonstrate it alone.

| Assembly | C++ GUI |
|---|---|
| Create, open, read, write, close, delete, rename | Screens and dialogs |
| Add, update, delete, duplicate check | Listing (reads the file) |
| Basic validation, console view and ID search | Name search, filter, sort, statistics, full validation |

## File format (160 bytes per record)
status 1, ID 6, name 25, father 25, age 2, gender 1, department 4, semester 1,
phone 15, email 30, address 40, date 8, CR LF. Text is padded with spaces.

## Assembly procedures
`find` reads records and compares IDs with `REPE CMPSB`. `add_rec` writes at end
of file if the ID is new. `update_rec` seeks back 160 bytes (AH=42h) and overwrites.
`delete_rec` copies other records to `TEMP.DAT`, deletes the old file (41h) and
renames the copy (56h). Other INT 21h services: 3Ch, 3Dh, 3Eh, 3Fh, 40h.

## Setup
1. Install Visual Studio (Desktop development with C++), EMU8086 and DOSBox 0.74-3.
2. Compile `asm/SMS.ASM` in EMU8086 and save it as `SMS.COM` in `asm/`.
3. In Visual Studio: File > Open > Folder, pick `SmartSMS`, choose `SmartSMS.exe` as startup item, Ctrl+F5.
4. If DOSBox is installed elsewhere, set the `DOSBOX` environment variable before starting Visual Studio.
5. Click "Add samples" for test data.

## Tests
| Action | Expected |
|---|---|
| Add a valid student | Appears in table and totals |
| Add the same ID | Duplicate message |
| Age `abc` | Validation warning |
| Search part of a name or ID | Matching rows |
| Filter CS, tick Sort by ID | Only CS, ascending |
| Edit phone, restart app | New phone remains |
| Delete, choose No then Yes | Kept, then removed |
| Run SMS.COM in DOSBox, press 2 | Records printed |

## Screenshots
Press Win+Shift+S on: Dashboard, Students, Add form, delete confirmation, DOSBox menu.

## Limitations
One user at a time; ASCII only; IDs are exactly six digits; no backup if power
fails between delete and rename (TEMP.DAT survives). DOSBox may briefly open on
some systems. EMU8086's own emulator uses its virtual drive folder for files,
so its data is separate from the DOSBox data.

## Viva
1. **Why fixed-length records?** Each is 160 bytes, so update can seek back and overwrite.
2. **What does CF mean after INT 21h?** Set means the call failed; AX holds the error.
3. **What is a file handle?** A number DOS returns on open, passed in BX.
4. **How is delete done?** Copy all other records to a temp file, then rename it.
5. **Why DS:DX and ES:DI for rename?** Old name and new name; in a .COM, DS = ES.
6. **CALL vs JMP?** CALL saves the return address on the stack for RET; JMP does not.
7. **Why org 100h?** DOS loads a .COM after the 256-byte PSP.
