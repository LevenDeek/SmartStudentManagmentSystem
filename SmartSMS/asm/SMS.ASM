#make_COM#
org 100h
jmp start

; Record = 160 bytes, fixed width, space padded
; status1 id6 name25 father25 age2 gender1 dept4 sem1
; phone15 email30 address40 date8 CR LF
REC equ 160

reqfile db 'REQ.DAT',0
resfile db 'RES.DAT',0
dbfile  db 'STUDENTS.DAT',0
tmpfile db 'TEMP.DAT',0
req_cmd db 0              ; req_cmd + req = 161-byte request
req     db 160 dup(' ')
cur     db 160 dup(0)     ; record read from disk
status  db '0'
handle  dw 0
thand   dw 0
inbuf   db 42,0,42 dup(0)

menu db 13,10,'1 Add  2 View  3 Search  4 Update  5 Delete  6 Exit: $'
nl   db 13,10,'$'
sure db 13,10,'Delete this student? (Y/N): $'
m0 db 13,10,'Success$'
m1 db 13,10,'Duplicate ID$'
m2 db 13,10,'Not found$'
m3 db 13,10,'Invalid input$'
m4 db 13,10,'File error$'
msgs dw m0,m1,m2,m3,m4

p0 db 13,10,'Status (A/I): $'
p1 db 13,10,'ID (6 digits): $'
p2 db 13,10,'Full name: $'
p3 db 13,10,'Father name: $'
p4 db 13,10,'Age (2 digits): $'
p5 db 13,10,'Gender (M/F): $'
p6 db 13,10,'Department: $'
p7 db 13,10,'Semester (1-8): $'
p8 db 13,10,'Phone: $'
p9 db 13,10,'Email: $'
pa db 13,10,'Address: $'
pb db 13,10,'Date (YYYYMMDD): $'
; table: prompt, offset, length
table dw p0,0,1
f_id  dw p1,1,6
      dw p2,7,25, p3,32,25, p4,57,2, p5,59,1, p6,60,4
      dw p7,64,1, p8,65,15, p9,80,30, pa,110,40, pb,150,8

start:
    cld
    mov ax, 3D00h          ; GUI mode if REQ.DAT exists
    lea dx, reqfile
    int 21h
    jc console
    mov bx, ax
    mov ah, 3Fh
    mov cx, 161
    lea dx, req_cmd
    int 21h
    mov ah, 3Eh
    int 21h
    call dispatch
    call respond
    int 20h

console:
    lea dx, menu
    call print
    mov ah, 1
    int 21h
    cmp al, '6'
    je quit
    cmp al, '2'
    je c_view
    cmp al, '1'
    je c_add
    cmp al, '3'
    je c_search
    cmp al, '4'
    je c_update
    cmp al, '5'
    je c_delete
    jmp console
quit:
    int 20h
c_view:
    call view
    jmp console
c_add:
    mov req_cmd, 'A'
    call read_all
    jmp run
c_update:
    mov req_cmd, 'U'
    call read_all
    jmp run
c_delete:
    mov req_cmd, 'D'
    lea si, f_id
    call read_field
    lea dx, sure
    call print
    mov ah, 1
    int 21h
    and al, 0DFh           ; to upper case
    cmp al, 'Y'
    jne console
run:
    call dispatch
    call show_status
    jmp console
c_search:
    lea si, f_id
    call read_field
    call find
    jc s_none
    lea dx, nl
    call print
    call print_rec
    call close_db
    jmp console
s_none:
    call close_db
    mov status, '2'
    call show_status
    jmp console

print proc
    mov ah, 9
    int 21h
    ret
print endp

show_status proc
    mov bl, status
    sub bl, '0'
    mov bh, 0
    add bx, bx
    mov dx, msgs[bx]
    call print
    ret
show_status endp

; SI = table entry. Reads one field into req
read_field proc
    mov dx, [si]
    call print
    mov di, [si+2]
    add di, offset req
    mov cx, [si+4]
    push di
    push cx
    mov al, ' '
    rep stosb
    pop cx
    pop di
    mov al, cl
    inc al
    mov inbuf, al          ; DOS limits typing to field width
    mov ah, 0Ah
    lea dx, inbuf
    int 21h
    mov cl, [inbuf+1]
    mov ch, 0
    jcxz rf_done
    lea si, inbuf+2
    rep movsb
rf_done:
    ret
read_field endp

read_all proc
    lea si, table
    mov cx, 12
ra_next:
    push cx
    push si
    call read_field
    pop si
    pop cx
    add si, 6
    loop ra_next
    ret
read_all endp

dispatch proc
    mov req+158, 13
    mov req+159, 10
    cmp req_cmd, 'A'
    je d_add
    cmp req_cmd, 'U'
    je d_upd
    cmp req_cmd, 'D'
    je d_del
    mov status, '3'
    ret
d_add:
    call add_rec
    ret
d_upd:
    call update_rec
    ret
d_del:
    call delete_rec
    ret
dispatch endp

; CF=1 if ID, name, age, semester or status is bad
validate proc
    cmp req, 'A'
    je v_id
    cmp req, 'I'
    jne v_bad
v_id:
    lea si, req+1
    mov cx, 6
    call digits
    jc v_bad
    cmp req+7, ' '
    je v_bad
    lea si, req+57
    mov cx, 2
    call digits
    jc v_bad
    cmp req+64, '1'
    jb v_bad
    cmp req+64, '8'
    ja v_bad
    clc
    ret
v_bad:
    stc
    ret
validate endp

digits proc
dg_next:
    mov al, [si]
    cmp al, '0'
    jb dg_bad
    cmp al, '9'
    ja dg_bad
    inc si
    loop dg_next
    clc
    ret
dg_bad:
    stc
    ret
digits endp

; open STUDENTS.DAT read/write, create it if missing
open_db proc
    mov ax, 3D02h
    lea dx, dbfile
    int 21h
    jnc od_ok
    cmp ax, 2              ; only create when not found
    jne fatal
    mov ah, 3Ch
    mov cx, 0
    lea dx, dbfile
    int 21h
    jc fatal
od_ok:
    mov handle, ax
    ret
open_db endp

close_db proc
    mov bx, handle
    mov ah, 3Eh
    int 21h
    ret
close_db endp

read_rec proc              ; CF=1 at end of file
    mov bx, handle
    mov ah, 3Fh
    mov cx, REC
    lea dx, cur
    int 21h
    jc fatal
    cmp ax, REC            ; CF=1 when fewer bytes
    ret
read_rec endp

write_rec proc             ; BX=handle, DX=buffer
    mov ah, 40h
    mov cx, REC
    int 21h
    jc fatal
    cmp ax, REC
    jne fatal
    ret
write_rec endp

match_id proc              ; ZF=1 if IDs equal
    lea si, cur+1
    lea di, req+1
    mov cx, 6
    repe cmpsb
    ret
match_id endp

find proc                  ; CF=0 found. File stays open
    call open_db
fd_next:
    call read_rec
    jc fd_none
    call match_id
    jne fd_next
    clc
    ret
fd_none:
    stc
    ret
find endp

add_rec proc
    call validate
    jc a_bad
    call find
    jnc a_dup
    mov bx, handle         ; pointer is at end
    lea dx, req
    call write_rec
    mov status, '0'
    jmp a_close
a_dup:
    mov status, '1'
a_close:
    call close_db
    ret
a_bad:
    mov status, '3'
    ret
add_rec endp

update_rec proc
    call validate
    jc u_bad
    call find
    jc u_none
    mov bx, handle
    mov ax, 4201h          ; seek back one record
    mov cx, 0FFFFh
    mov dx, 0FF60h         ; -160
    int 21h
    jc fatal
    lea dx, req
    call write_rec
    mov status, '0'
    jmp u_close
u_none:
    mov status, '2'
u_close:
    call close_db
    ret
u_bad:
    mov status, '3'
    ret
update_rec endp

delete_rec proc
    call find
    jc x_none
    call close_db
    call open_db           ; restart from first record
    mov ah, 3Ch
    mov cx, 0
    lea dx, tmpfile
    int 21h
    jc fatal
    mov thand, ax
x_copy:
    call read_rec
    jc x_done
    call match_id
    je x_copy              ; skip the deleted one
    mov bx, thand
    lea dx, cur
    call write_rec
    jmp x_copy
x_done:
    call close_db
    mov bx, thand
    mov ah, 3Eh
    int 21h
    mov ah, 41h            ; remove old file
    lea dx, dbfile
    int 21h
    jc fatal
    mov ah, 56h            ; rename TEMP to STUDENTS
    lea dx, tmpfile
    lea di, dbfile
    int 21h
    jc fatal
    mov status, '0'
    ret
x_none:
    call close_db
    mov status, '2'
    ret
delete_rec endp

print_rec proc
    lea si, cur
    mov cx, REC
pr_next:
    mov dl, [si]
    mov ah, 2
    int 21h
    inc si
    loop pr_next
    ret
print_rec endp

view proc
    lea dx, nl
    call print
    call open_db
vw_next:
    call read_rec
    jc vw_done
    call print_rec
    jmp vw_next
vw_done:
    call close_db
    ret
view endp

respond proc
    mov ah, 3Ch
    mov cx, 0
    lea dx, resfile
    int 21h
    jc r_done
    mov bx, ax
    mov ah, 40h
    mov cx, 1
    lea dx, status
    int 21h
    mov ah, 3Eh
    int 21h
r_done:
    ret
respond endp

fatal:
    mov status, '4'
    call show_status
    call respond
    int 20h
