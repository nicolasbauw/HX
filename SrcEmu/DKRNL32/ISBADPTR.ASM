
	.386
if ?FLAT
	.MODEL FLAT, stdcall
else
	.MODEL SMALL, stdcall
endif
	option proc:private
	option casemap:none

	include winbase.inc
	include dkrnl32.inc
	include macros.inc

	assume fs:nothing

	.CODE

IsBadReadPtr proc public pMem:dword, dwSize:dword

	xor edx, edx
	push offset exception_read
	push fs:[edx]
	mov fs:[edx], esp

	mov eax,1		;1 means error!
	mov ecx, pMem
	mov dl,[ecx]
	add ecx, dwSize
	mov dl,[ecx-1]
	dec eax			;this code doesn't run if ptr was bad
donebrp:
	xor edx, edx
	pop fs:[edx]
	pop ecx			;adjust stack (offset exception)
	@strace <[ebp+4], ": IsBadReadPtr(", pMem, ", ", dwSize, ")=", eax>
	ret
exception_read:
	mov eax, [esp+12]	;get context
	mov [eax].CONTEXT.rEip, offset donebrp
	@strace <"*** exception caught inside IsBadReadPtr()">
	xor eax, eax		;== _XCPT_CONTINUE_EXECUTION
	retn
	align 4

IsBadReadPtr endp

IsBadWritePtr proc public pMem:dword, dwSize:dword

	xor edx, edx
	push offset exception_write
	push fs:[edx]
	mov fs:[edx], esp

	mov eax,1		 ;1 means: yes, pointer is BAD!
	mov ecx, pMem
	or byte ptr [ecx],00
	add ecx, dwSize
	or byte ptr [ecx-1],00
	dec eax
donebwp:
	xor edx, edx
	pop fs:[edx]
	pop ecx			;adjust stack (offset exception)
	@strace <[ebp+4], ": IsBadWritePtr(", pMem, ", ", dwSize, ")=", eax>
	ret
exception_write:
	mov eax, [esp+12]	;get context
	mov [eax].CONTEXT.rEip, offset donebwp
	xor eax, eax		;== _XCPT_CONTINUE_EXECUTION
	@strace <"*** exception caught inside IsBadWritePtr()">
	retn
	align 4

IsBadWritePtr endp

;--- _IsBadBuffer: is any page of [pMem, pMem+dwSize) not accessible?
;--- Unlike IsBadReadPtr/IsBadWritePtr (first and last byte only), every page
;--- is probed. Used by ReadFile/WriteFile: the DOS read/write copies the data
;--- in the DPMI host, where a page fault cannot reach the caller's SEH and is
;--- fatal; Windows fails the call with ERROR_NOACCESS instead (a Delphi demo
;--- reads past a heap block into a page the memory manager has decommitted).
;--- bWrite: 1 = probe for write (lock or byte, contents unchanged).
;--- returns eax=1 if bad, 0 if ok (a size of 0 is ok).

_IsBadBuffer proc public pMem:dword, dwSize:dword, bWrite:dword

	xor edx, edx
	push offset exception_buf
	push fs:[edx]
	mov fs:[edx], esp

	mov eax, 1
	mov ecx, dwSize
	jecxz okbuf
	mov edx, pMem
	dec ecx
	add ecx, edx		;ecx = last byte
	jc donebuf		;range wraps around: bad
nextpage:
	.if (bWrite)
		lock or byte ptr [edx], 0
	.else
		cmp byte ptr [edx], 0
	.endif
	and edx, 0FFFFF000h
	add edx, 1000h
	jc okbuf
	cmp edx, ecx
	jbe nextpage
okbuf:
	xor eax, eax
donebuf:
	xor edx, edx
	pop fs:[edx]
	pop ecx			;adjust stack (offset exception)
	ret
exception_buf:
	mov eax, [esp+4]	;exception record
	cmp [eax].EXCEPTION_RECORD.ExceptionCode, EXCEPTION_ACCESS_VIOLATION
	jnz @F
	mov eax, [esp+12]	;get context
	mov [eax].CONTEXT.rEip, offset donebuf
	@strace <"*** exception caught inside _IsBadBuffer()">
	xor eax, eax		;== _XCPT_CONTINUE_EXECUTION
	retn
@@:
	mov eax, 1		;== _XCPT_CONTINUE_SEARCH
	retn
	align 4

_IsBadBuffer endp

IsBadCodePtr proc public pFunc:dword

	invoke IsBadReadPtr, pFunc, 1
	@strace <[ebp+4], ": IsBadCodePtr(", pFunc, ")=", eax>
	ret
	align 4

IsBadCodePtr endp

IsBadHugeReadPtr proc public pMem:dword, dwSize:dword

	invoke IsBadReadPtr, pMem, dwSize
	@strace <[ebp+4], ": IsBadHugeReadPtr(", pMem, ", ", dwSize, ")=", eax>
	ret
	align 4

IsBadHugeReadPtr endp

IsBadHugeWritePtr proc public pMem:dword, dwSize:dword

	invoke IsBadWritePtr, pMem, dwSize
	@strace <[ebp+4], ": IsBadHugeWritePtr(", pMem, ", ", dwSize, ")=", eax>
	ret
	align 4

IsBadHugeWritePtr endp

	end
