
	.386
if ?FLAT
	.MODEL FLAT, stdcall
else
	.MODEL SMALL, stdcall
endif
	option casemap:none
	option proc:private

	include winbase.inc
	include dkrnl32.inc
	include macros.inc

	.DATA

;--- last value returned: the time never goes back (see GetTickCount)
g_qwLastTick	dd 0, 0

	.CODE

;--- this function may be called during interrupt time
;--- SS is unknown

GetTickCount64 proc public
GetTickCount64 endp	;fall thru
GetTickCount proc public

	call g_dwGetTimerValuems	;this gets ticks in 1/1000 sec units
;--- the BIOS tick count at 046Ch and the PIT counter are read separately: once the counter
;--- has restarted but IRQ 0 has not yet been served (interrupts disabled, or an emulator that
;--- delivers it a bit late), the value is up to 55 ms behind the previous one. Windows'
;--- GetTickCount/timeGetTime never go back; fg_2000 (Firg 2000) ends its demo as soon as
;--- timeGetTime is lower than a value it has already read. Keep the time monotonic.
;--- A step back of a second or more is not this (the tick count at 046Ch restarts at midnight):
;--- the new value is taken then.
	push eax
	push edx
	sub eax, g_qwLastTick
	sbb edx, g_qwLastTick+4
	jns newer			;not lower than the last value
	cmp edx, -1
	jnz newer			;far back: midnight
	cmp eax, -1000
	jb newer
	pop edx				;less than a second back: the last value again
	pop eax
	mov eax, g_qwLastTick
	mov edx, g_qwLastTick+4
	jmp done
newer:
	pop edx
	pop eax
	mov g_qwLastTick, eax
	mov g_qwLastTick+4, edx
done:
ifdef _DEBUG
	.if (cs:g_dwDebugFlags & DBGF_WAIT)
		@strace  <"GetTickCount()=", eax>
	.endif
endif
	ret
	align 4
GetTickCount endp


	end
