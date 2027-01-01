; Own stand-in program for tests/load.py, assembled with: nasm -f bin load.asm
org 0
bits 16
; fake SLH.EXE, own code: A) 91 ticks polling like the game's input loop, B) 91 ticks of drawing and arithmetic, then quits
start: push cs
 pop ds
 mov ax,9000h
 mov es,ax
 mov ax,13h
 int 10h
 push ds
 pop es
 call ticks
 add ax,91
 mov [lim],ax
waitl: mov cx,40
.a: push cx
 call near item
 pop cx
 loop .a
 mov ah,1
 int 16h
 mov ax,3
 int 33h
 mov [mx],cx
 call ticks
 cmp ax,[lim]
 jl waitl
 add word [lim],91
busy: mov ax,0A000h
 mov es,ax
 xor di,di
 mov bp,[phase]
 inc word [phase]
 mov dx,100
.row: mov cx,160
 mov si,buf
.px: lodsb
 add ax,bp
 xor al,dl
 test al,1
 jz .skip
 mov [es:di],al
.skip: inc di
 loop .px
 push dx
 mov ax,bp
 xor dx,dx
 mov bx,7
 div bx
 add [sum],ax
 adc word [sum+2],0
 pop dx
 add di,160
 dec dx
 jnz .row
 push ds
 pop es
 call near item
 inc dword [frames]
 call ticks
 cmp ax,[lim]
 jl busy
 mov ax,4C00h
 int 21h
ticks: push es
 xor ax,ax
 mov es,ax
 mov ax,[es:46Ch]
 pop es
 ret
item: push bp
 mov bp,sp
 sub sp,20
 push si
 push di
 mov si,buf
 lea di,[bp-20]
 push ds
 push ss
 pop es
 mov cx,10
 rep movsw
 pop ds
 push ds
 pop es
 mov ax,[bp-12]
 cmp ax,[buf]
 jge .x
 add ax,3
 mov [tmp],ax
.x: mov ax,[lim]
 sub ax,[mx]
 mov cx,55
 xor dx,dx
 div cx
 mov [tmp],ax
 pop di
 pop si
 mov sp,bp
 pop bp
 ret
align 2
lim dw 0
mx dw 0
tmp dw 0
phase dw 0
sum dd 0
frames dd 0
buf times 176 db 5Ah
stk equ ($-start+15)/16
