; start.asm: where ParlorNet Link starts. A Windows 3.x application needs no C library: this sets up the task
; as Windows asks (InitTask, WaitEvent, InitApp), calls WinMain, and ends the task with DOS function 4Ch
; through DOS3Call, Windows' own way to make a DOS call.
        .286
        name    start

        extrn   INITTASK:far
        extrn   WAITEVENT:far
        extrn   INITAPP:far
        extrn   DOS3CALL:far
        extrn   WINMAIN:near

DGROUP  group   _NULL, _DATA, CONST, CONST2, _BSS

; the first 16 bytes of the data segment belong to Windows (InitTask keeps the task's stack and heap there)
_NULL   segment para public 'BEGDATA'
        dw      8 dup (0)
_NULL   ends
_DATA   segment word public 'DATA'
_DATA   ends
CONST   segment word public 'DATA'
CONST   ends
CONST2  segment word public 'DATA'
CONST2  ends
_BSS    segment word public 'BSS'
_BSS    ends

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        public  _cstart_, _wstart_, _small_code_
_small_code_:
_cstart_:
_wstart_:
start:
        xor     bp, bp
        push    bp
        call    INITTASK        ; di hInstance, si hPrevInstance, es:bx the command line, dx nCmdShow
        or      ax, ax
        jz      failed
        push    di              ; WinMain's arguments, left to right
        push    si
        push    es
        push    bx
        push    dx
        push    di              ; InitApp's
        xor     ax, ax
        push    ax              ; WaitEvent's
        call    WAITEVENT
        call    INITAPP
        or      ax, ax
        jz      failed
        call    WINMAIN
        jmp     short finish
failed:
        mov     al, 0FFh
finish:
        mov     ah, 4Ch
        call    DOS3CALL
_TEXT   ends
        end     start
