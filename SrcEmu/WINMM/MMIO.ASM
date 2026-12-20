
;--- implements the mmioXXX functions (buffered file i/o, RIFF chunks)
;--- I/O procedures: "DOS " (disk files, built-in), "MEM " (memory files,
;--- built-in, not expandable) and the ones installed with mmioInstallIOProc.
;--- HMMIO is the address of an MMIOOBJ, which starts with the MMIOINFO
;--- given to the I/O procedure.

	.386
if ?FLAT
	.MODEL FLAT, stdcall
else
	.MODEL SMALL, stdcall
endif
	option casemap:none
	option proc:private

	include winbase.inc
	include winerror.inc
	include mmsystem.inc
	include macros.inc

MMIOINFO struct
dwFlags		dd ?
fccIOProc	dd ?
pIOProc		dd ?
wErrorRet	dd ?
htask		dd ?
cchBuffer	dd ?
pchBuffer	dd ?
pchNext		dd ?
pchEndRead	dd ?
pchEndWrite	dd ?
lBufOffset	dd ?
lDiskOffset	dd ?
adwInfo		dd 3 dup (?)
dwReserved1	dd ?
dwReserved2	dd ?
hmmio		dd ?
MMIOINFO ends

MMCKINFO struct
ckid		dd ?
cksize		dd ?
fccType		dd ?
dwDataOffset dd ?
dwFlags		dd ?
MMCKINFO ends

MMIOOBJ struct
info		MMIOINFO <>
bOwnBuf		dd ?	;buffer allocated by mmio
MMIOOBJ ends

;--- FOURCCs (as dwords: first char in the low byte)
FOURCC_RIFF	equ 46464952h
FOURCC_LIST	equ 5453494Ch
FOURCC_DOS	equ 20534F44h
FOURCC_MEM	equ 204D454Dh

MMIO_RWMODE		equ 00000003h
MMIO_READ		equ 00000000h
MMIO_WRITE		equ 00000001h
MMIO_READWRITE	equ 00000002h
MMIO_SHAREMODE	equ 00000070h
MMIO_EXCLUSIVE	equ 00000010h
MMIO_DENYWRITE	equ 00000020h
MMIO_DENYREAD	equ 00000030h
MMIO_DENYNONE	equ 00000040h
MMIO_CREATE		equ 00001000h
MMIO_PARSE		equ 00000100h
MMIO_DELETE		equ 00000200h
MMIO_EXIST		equ 00004000h
MMIO_ALLOCBUF	equ 00010000h
MMIO_GETTEMP	equ 00020000h
MMIO_DIRTY		equ 10000000h

MMIO_FHOPEN		equ 0010h	;mmioClose
MMIO_EMPTYBUF	equ 0010h	;mmioFlush
MMIO_TOUPPER	equ 0010h	;mmioStringToFOURCC
MMIO_INSTALLPROC equ 00010000h
MMIO_GLOBALPROC	equ 10000000h
MMIO_REMOVEPROC	equ 00020000h
MMIO_UNICODEPROC equ 01000000h
MMIO_FINDPROC	equ 00040000h
MMIO_FINDCHUNK	equ 0010h
MMIO_FINDRIFF	equ 0020h
MMIO_FINDLIST	equ 0040h
MMIO_CREATERIFF	equ 0020h
MMIO_CREATELIST	equ 0040h

MMIOM_READ		equ 0
MMIOM_WRITE		equ 1
MMIOM_SEEK		equ 2
MMIOM_OPEN		equ 3
MMIOM_CLOSE		equ 4
MMIOM_WRITEFLUSH equ 5
MMIOM_RENAME	equ 6

MMIOERR_FILENOTFOUND	equ 257
MMIOERR_OUTOFMEMORY		equ 258
MMIOERR_CANNOTOPEN		equ 259
MMIOERR_CANNOTCLOSE		equ 260
MMIOERR_CANNOTREAD		equ 261
MMIOERR_CANNOTWRITE		equ 262
MMIOERR_CANNOTSEEK		equ 263
MMIOERR_CANNOTEXPAND	equ 264
MMIOERR_CHUNKNOTFOUND	equ 265
MMIOERR_UNBUFFERED		equ 266
MMIOERR_PATHNOTFOUND	equ 267
MMIOERR_ACCESSDENIED	equ 268
MMIOERR_SHARINGVIOLATION equ 269
MMIOERR_TOOMANYOPENFILES equ 271
MMIOERR_INVALIDFILE		equ 272

MMIO_DEFAULTBUFFER	equ 8192

ifndef SEEK_SET
SEEK_SET	equ 0
SEEK_CUR	equ 1
SEEK_END	equ 2
endif
?MAXPROCS			equ 16

	.DATA

g_IOProcs	dd ?MAXPROCS * 2 dup (0)	;installed procs: FOURCC, address

	.CODE

;--- built-in I/O procedure for disk files; adwInfo[0] is the file handle

_dosioproc proc uses ebx esi lpmmioinfo:ptr MMIOINFO, uMsg:DWORD, lParam1:DWORD, lParam2:DWORD

local	dwCnt:DWORD
local	dwAccess:DWORD
local	dwShare:DWORD

	mov ebx, lpmmioinfo
	mov eax, uMsg
	.if (eax == MMIOM_READ)
		invoke ReadFile, [ebx].MMIOINFO.adwInfo, lParam1, lParam2, addr dwCnt, 0
		.if (eax)
			mov eax, dwCnt
			add [ebx].MMIOINFO.lDiskOffset, eax
		.else
			or eax, -1
		.endif
	.elseif ((eax == MMIOM_WRITE) || (eax == MMIOM_WRITEFLUSH))
		invoke WriteFile, [ebx].MMIOINFO.adwInfo, lParam1, lParam2, addr dwCnt, 0
		.if (eax)
			.if (uMsg == MMIOM_WRITEFLUSH)
				invoke FlushFileBuffers, [ebx].MMIOINFO.adwInfo
			.endif
			mov eax, dwCnt
			add [ebx].MMIOINFO.lDiskOffset, eax
		.else
			or eax, -1
		.endif
	.elseif (eax == MMIOM_SEEK)
		invoke SetFilePointer, [ebx].MMIOINFO.adwInfo, lParam1, 0, lParam2
		.if (eax != -1)
			mov [ebx].MMIOINFO.lDiskOffset, eax
		.endif
	.elseif (eax == MMIOM_OPEN)
		xor eax, eax
		mov [ebx].MMIOINFO.lDiskOffset, eax
		.if (lParam1)		;no file name: the handle is in adwInfo[0]
			mov ecx, [ebx].MMIOINFO.dwFlags
			mov edx, ecx
			and edx, MMIO_RWMODE
			.if (edx == MMIO_WRITE)
				mov dwAccess, GENERIC_WRITE
			.elseif (edx == MMIO_READWRITE)
				mov dwAccess, GENERIC_READ or GENERIC_WRITE
			.else
				mov dwAccess, GENERIC_READ
			.endif
			and ecx, MMIO_SHAREMODE
			.if (ecx == MMIO_EXCLUSIVE)
				mov dwShare, 0
			.elseif (ecx == MMIO_DENYWRITE)
				mov dwShare, FILE_SHARE_READ
			.elseif (ecx == MMIO_DENYREAD)
				mov dwShare, FILE_SHARE_WRITE
			.else
				mov dwShare, FILE_SHARE_READ or FILE_SHARE_WRITE
			.endif
			mov ecx, OPEN_EXISTING
			.if ([ebx].MMIOINFO.dwFlags & MMIO_CREATE)
				mov ecx, CREATE_ALWAYS
			.endif
			invoke CreateFileA, lParam1, dwAccess, dwShare, 0, ecx, FILE_ATTRIBUTE_NORMAL, 0
			.if (eax == -1)
				invoke GetLastError
				.if (eax == ERROR_FILE_NOT_FOUND)
					mov eax, MMIOERR_FILENOTFOUND
				.elseif (eax == ERROR_PATH_NOT_FOUND)
					mov eax, MMIOERR_PATHNOTFOUND
				.elseif (eax == ERROR_ACCESS_DENIED)
					mov eax, MMIOERR_ACCESSDENIED
				.elseif (eax == ERROR_SHARING_VIOLATION)
					mov eax, MMIOERR_SHARINGVIOLATION
				.elseif (eax == ERROR_TOO_MANY_OPEN_FILES)
					mov eax, MMIOERR_TOOMANYOPENFILES
				.else
					mov eax, MMIOERR_CANNOTOPEN
				.endif
			.else
				mov [ebx].MMIOINFO.adwInfo, eax
				xor eax, eax
			.endif
		.endif
	.elseif (eax == MMIOM_CLOSE)
		.if (!(lParam1 & MMIO_FHOPEN))
			invoke CloseHandle, [ebx].MMIOINFO.adwInfo
		.endif
		xor eax, eax
	.elseif (eax == MMIOM_RENAME)
		invoke MoveFileA, lParam1, lParam2
		.if (eax)
			xor eax, eax
		.else
			mov eax, MMIOERR_FILENOTFOUND
		.endif
	.else
		or eax, -1
	.endif
	ret
	align 4

_dosioproc endp

;--- built-in I/O procedure for memory files: the buffer is the file,
;--- reads, writes and seeks are done by the mmio functions themselves.

_memioproc proc lpmmioinfo:ptr MMIOINFO, uMsg:DWORD, lParam1:DWORD, lParam2:DWORD

	mov eax, uMsg
	.if ((eax == MMIOM_OPEN) || (eax == MMIOM_CLOSE))
		xor eax, eax
	.else
		or eax, -1
	.endif
	ret
	align 4

_memioproc endp

;--- find the I/O procedure of a FOURCC (installed ones first)

_findproc proc fcc:DWORD

	mov eax, fcc
	mov ecx, offset g_IOProcs
	mov edx, ?MAXPROCS
	.while (edx)
		.if ((eax == [ecx]) && (dword ptr [ecx+4]))
			mov eax, [ecx+4]
			ret
		.endif
		add ecx, 8
		dec edx
	.endw
	.if (eax == FOURCC_DOS)
		mov eax, offset _dosioproc
	.elseif (eax == FOURCC_MEM)
		mov eax, offset _memioproc
	.else
		xor eax, eax
	.endif
	ret
	align 4

_findproc endp

;--- the FOURCC of a compound file name ("NAME.EXT+ELEMENT": "EXT "), 0 if none

_fccfromname proc uses esi szFilename:ptr BYTE

local	fcc:DWORD

	xor eax, eax
	mov esi, szFilename
	.if (esi)
		mov edx, esi
		.while (byte ptr [esi])
			.break .if (byte ptr [esi] == '+')
			.if (byte ptr [esi] == '.')
				lea edx, [esi+1]
			.endif
			inc esi
		.endw
		.if ((byte ptr [esi] == '+') && (edx != szFilename))
			mov fcc, '    '
			xor ecx, ecx
			.while ((edx < esi) && (ecx < 4))
				mov al, [edx]
				.if ((al >= 'a') && (al <= 'z'))
					sub al, 'a' - 'A'
				.endif
				mov byte ptr fcc[ecx], al
				inc ecx
				inc edx
			.endw
			mov eax, fcc
		.endif
	.endif
	ret
	align 4

_fccfromname endp

_ioproc proc pObj:ptr MMIOOBJ, uMsg:DWORD, lParam1:DWORD, lParam2:DWORD

	mov eax, pObj
	push lParam2
	push lParam1
	push uMsg
	push eax
	call [eax].MMIOOBJ.info.pIOProc
	ret
	align 4

_ioproc endp

;--- check a HMMIO

_getobj proc hmmio:DWORD

	mov eax, hmmio
	.if (eax)
		.if ([eax].MMIOOBJ.info.hmmio != eax)
			xor eax, eax
		.endif
	.endif
	ret
	align 4

_getobj endp

;--- current position in the file

_curpos proc pObj:ptr MMIOOBJ

	mov ecx, pObj
	.if ([ecx].MMIOOBJ.info.pchBuffer)
		mov eax, [ecx].MMIOOBJ.info.pchNext
		sub eax, [ecx].MMIOOBJ.info.pchBuffer
		add eax, [ecx].MMIOOBJ.info.lBufOffset
	.else
		mov eax, [ecx].MMIOOBJ.info.lDiskOffset
	.endif
	ret
	align 4

_curpos endp

;--- write a modified buffer to the file. Valid data: up to pchEndRead or pchNext,
;--- whichever is further. Returns 0 or an MMIOERR code.

_flush proc uses ebx esi pObj:ptr MMIOOBJ

	mov ebx, pObj
	xor eax, eax
	.if ((![ebx].MMIOOBJ.info.pchBuffer) || ([ebx].MMIOOBJ.info.fccIOProc == FOURCC_MEM))
		ret
	.endif
	.if (!([ebx].MMIOOBJ.info.dwFlags & MMIO_DIRTY))
		ret
	.endif
	mov esi, [ebx].MMIOOBJ.info.pchNext
	.if (esi < [ebx].MMIOOBJ.info.pchEndRead)
		mov esi, [ebx].MMIOOBJ.info.pchEndRead
	.endif
	sub esi, [ebx].MMIOOBJ.info.pchBuffer
	mov eax, [ebx].MMIOOBJ.info.lBufOffset
	.if (eax != [ebx].MMIOOBJ.info.lDiskOffset)
		invoke _ioproc, ebx, MMIOM_SEEK, eax, SEEK_SET
		.if (eax == -1)
			mov eax, MMIOERR_CANNOTSEEK
			ret
		.endif
	.endif
	.if (esi)
		invoke _ioproc, ebx, MMIOM_WRITE, [ebx].MMIOOBJ.info.pchBuffer, esi
		.if (eax != esi)
			mov eax, MMIOERR_CANNOTWRITE
			ret
		.endif
	.endif
	and [ebx].MMIOOBJ.info.dwFlags, not MMIO_DIRTY
	add esi, [ebx].MMIOOBJ.info.pchBuffer
	mov [ebx].MMIOOBJ.info.pchEndRead, esi
	xor eax, eax
	ret
	align 4

_flush endp

;--- flush the buffer and move it to file offset "pos" (empty)

_rebase proc pObj:ptr MMIOOBJ, pos:DWORD

	invoke _flush, pObj
	.if (!eax)
		mov ecx, pObj
		mov edx, pos
		mov [ecx].MMIOOBJ.info.lBufOffset, edx
		mov edx, [ecx].MMIOOBJ.info.pchBuffer
		mov [ecx].MMIOOBJ.info.pchNext, edx
		mov [ecx].MMIOOBJ.info.pchEndRead, edx
	.endif
	ret
	align 4

_rebase endp

;--- fill the (empty, clean) buffer from the file at lBufOffset.
;--- returns the number of bytes read or -1

_fill proc uses ebx pObj:ptr MMIOOBJ

	mov ebx, pObj
	mov eax, [ebx].MMIOOBJ.info.lBufOffset
	.if (eax != [ebx].MMIOOBJ.info.lDiskOffset)
		invoke _ioproc, ebx, MMIOM_SEEK, eax, SEEK_SET
		cmp eax, -1
		jz exit
	.endif
	invoke _ioproc, ebx, MMIOM_READ, [ebx].MMIOOBJ.info.pchBuffer, [ebx].MMIOOBJ.info.cchBuffer
	mov ecx, [ebx].MMIOOBJ.info.pchBuffer
	.if (eax != -1)
		add ecx, eax
	.endif
	mov [ebx].MMIOOBJ.info.pchEndRead, ecx
exit:
	ret
	align 4

_fill endp

_freeobj proc pObj:ptr MMIOOBJ

	mov eax, pObj
	.if ([eax].MMIOOBJ.bOwnBuf && [eax].MMIOOBJ.info.pchBuffer)
		invoke LocalFree, [eax].MMIOOBJ.info.pchBuffer
	.endif
	invoke LocalFree, pObj
	ret
	align 4

_freeobj endp

;--- set the buffer of an object: pBuf=NULL and cch != 0: allocate one.
;--- the current position becomes lBufOffset.

_setbuffer proc uses ebx pObj:ptr MMIOOBJ, pBuf:ptr BYTE, cch:DWORD

local	pos:DWORD

	mov ebx, pObj
	invoke _curpos, ebx
	mov pos, eax
	.if ([ebx].MMIOOBJ.bOwnBuf && [ebx].MMIOOBJ.info.pchBuffer)
		invoke LocalFree, [ebx].MMIOOBJ.info.pchBuffer
	.endif
	mov [ebx].MMIOOBJ.bOwnBuf, 0
	mov [ebx].MMIOOBJ.info.pchBuffer, 0
	and [ebx].MMIOOBJ.info.dwFlags, not MMIO_ALLOCBUF
	mov eax, pBuf
	mov ecx, cch
	.if (ecx)
		.if (!eax)
			invoke LocalAlloc, LMEM_FIXED or LMEM_ZEROINIT, ecx
			.if (!eax)
				mov [ebx].MMIOOBJ.info.cchBuffer, eax
				mov eax, MMIOERR_OUTOFMEMORY
				ret
			.endif
			mov [ebx].MMIOOBJ.bOwnBuf, 1
			or [ebx].MMIOOBJ.info.dwFlags, MMIO_ALLOCBUF
		.endif
	.else
		xor eax, eax
	.endif
	mov ecx, cch
	mov [ebx].MMIOOBJ.info.pchBuffer, eax
	mov [ebx].MMIOOBJ.info.cchBuffer, ecx
	mov [ebx].MMIOOBJ.info.pchNext, eax
	mov [ebx].MMIOOBJ.info.pchEndRead, eax
	add eax, ecx
	mov [ebx].MMIOOBJ.info.pchEndWrite, eax
	mov eax, pos
	mov [ebx].MMIOOBJ.info.lBufOffset, eax
	xor eax, eax
	ret
	align 4

_setbuffer endp

mmioOpenA proc public uses ebx esi edi szFilename:ptr BYTE, lpmmioinfo:ptr MMIOINFO, dwOpenFlags:DWORD

local	pBuf:DWORD
local	cch:DWORD
local	szPath[MAX_PATH]:BYTE

	mov esi, lpmmioinfo
	mov eax, dwOpenFlags
	.if (eax & (MMIO_PARSE or MMIO_EXIST or MMIO_DELETE or MMIO_GETTEMP))
		.if (eax & MMIO_PARSE)
			invoke GetFullPathNameA, szFilename, MAX_PATH, addr szPath, 0
			.if (eax && (eax < 128))
				invoke lstrcpy, szFilename, addr szPath
				mov eax, 1
			.else
				xor eax, eax
			.endif
		.elseif (eax & MMIO_EXIST)
			invoke GetFileAttributesA, szFilename
			.if ((eax != -1) && !(eax & FILE_ATTRIBUTE_DIRECTORY))
				mov eax, 1
			.else
				xor eax, eax
			.endif
		.elseif (eax & MMIO_DELETE)
			invoke DeleteFileA, szFilename
			.if (eax)
				mov eax, 1
			.endif
		.else
			xor eax, eax
		.endif
		jmp exit
	.endif

	invoke LocalAlloc, LMEM_FIXED or LMEM_ZEROINIT, sizeof MMIOOBJ
	.if (!eax)
		mov ecx, MMIOERR_OUTOFMEMORY
		jmp error
	.endif
	mov ebx, eax
	mov [ebx].MMIOOBJ.info.hmmio, ebx
	mov eax, dwOpenFlags
	and eax, not MMIO_DIRTY
	mov [ebx].MMIOOBJ.info.dwFlags, eax
	xor eax, eax
	mov pBuf, eax
	mov cch, eax
	.if (esi)
		mov eax, [esi].MMIOINFO.fccIOProc
		mov ecx, [esi].MMIOINFO.pIOProc
		mov [ebx].MMIOOBJ.info.fccIOProc, eax
		mov [ebx].MMIOOBJ.info.pIOProc, ecx
		mov eax, [esi].MMIOINFO.adwInfo[0*4]
		mov ecx, [esi].MMIOINFO.adwInfo[1*4]
		mov edx, [esi].MMIOINFO.adwInfo[2*4]
		mov [ebx].MMIOOBJ.info.adwInfo[0*4], eax
		mov [ebx].MMIOOBJ.info.adwInfo[1*4], ecx
		mov [ebx].MMIOOBJ.info.adwInfo[2*4], edx
		mov eax, [esi].MMIOINFO.pchBuffer
		mov ecx, [esi].MMIOINFO.cchBuffer
		mov pBuf, eax
		mov cch, ecx
	.endif

;--- select the I/O procedure
	.if (![ebx].MMIOOBJ.info.pIOProc)
		mov eax, [ebx].MMIOOBJ.info.fccIOProc
		.if (!eax)
			invoke _fccfromname, szFilename
			.if (!eax)
				mov eax, FOURCC_DOS
			.endif
			mov [ebx].MMIOOBJ.info.fccIOProc, eax
		.endif
		invoke _findproc, eax
		.if (!eax)
			mov ecx, MMIOERR_INVALIDFILE
			jmp error2
		.endif
		mov [ebx].MMIOOBJ.info.pIOProc, eax
	.endif

;--- the buffer
	.if ([ebx].MMIOOBJ.info.fccIOProc == FOURCC_MEM)
		.if ((!cch) || ((!pBuf) && (!(dwOpenFlags & MMIO_ALLOCBUF))))
			mov ecx, MMIOERR_INVALIDFILE
			jmp error2
		.endif
		invoke _setbuffer, ebx, pBuf, cch
		.if (eax)
			mov ecx, eax
			jmp error2
		.endif
		.if (!(dwOpenFlags & MMIO_CREATE))
			mov eax, [ebx].MMIOOBJ.info.pchEndWrite
			mov [ebx].MMIOOBJ.info.pchEndRead, eax
		.endif
	.else
		xor eax, eax
		.if (dwOpenFlags & MMIO_ALLOCBUF)
			mov pBuf, eax
			.if (!cch)
				mov cch, MMIO_DEFAULTBUFFER
			.endif
		.elseif (!pBuf)
			mov cch, eax
		.endif
		invoke _setbuffer, ebx, pBuf, cch
		.if (eax)
			mov ecx, eax
			jmp error2
		.endif
	.endif

	invoke _ioproc, ebx, MMIOM_OPEN, szFilename, 0
	.if (eax)
		mov ecx, eax
		jmp error2
	.endif
	.if (esi)
		mov [esi].MMIOINFO.wErrorRet, 0
	.endif
	mov eax, ebx
exit:
	@strace <"mmioOpenA(", &szFilename, ", ", lpmmioinfo, ", ", dwOpenFlags, ")=", eax>
	ret
error2:
	push ecx
	invoke _freeobj, ebx
	pop ecx
error:
	.if (esi)
		mov [esi].MMIOINFO.wErrorRet, ecx
	.endif
	xor eax, eax
	jmp exit
	align 4

mmioOpenA endp

mmioOpenW proc public uses ebx szFilename:ptr WORD, lpmmioinfo:ptr MMIOINFO, dwOpenFlags:DWORD

local	szName[MAX_PATH]:BYTE

	xor ebx, ebx
	.if (szFilename)
		invoke WideCharToMultiByte, CP_ACP, 0, szFilename, -1, addr szName, MAX_PATH, 0, 0
		mov szName[MAX_PATH-1], 0
		lea ebx, szName
	.endif
	invoke mmioOpenA, ebx, lpmmioinfo, dwOpenFlags
	.if (eax && ebx && (dwOpenFlags & MMIO_PARSE))
		push eax
		invoke MultiByteToWideChar, CP_ACP, 0, ebx, -1, szFilename, 128
		pop eax
	.endif
	ret
	align 4

mmioOpenW endp

mmioClose proc public uses ebx hmmio:DWORD, uFlags:DWORD

	invoke _getobj, hmmio
	.if (!eax)
		mov eax, MMSYSERR_INVALHANDLE
		ret
	.endif
	mov ebx, eax
	invoke _flush, ebx
	push eax
	mov ecx, uFlags
	and ecx, MMIO_FHOPEN
	invoke _ioproc, ebx, MMIOM_CLOSE, ecx, 0
	mov [ebx].MMIOOBJ.info.hmmio, 0
	invoke _freeobj, ebx
	pop eax
	@strace <"mmioClose(", hmmio, ", ", uFlags, ")=", eax>
	ret
	align 4

mmioClose endp

mmioRead proc public uses ebx esi edi hmmio:DWORD, pch:ptr BYTE, cch:DWORD

local	dwTotal:DWORD

	invoke _getobj, hmmio
	.if (!eax)
		or eax, -1
		ret
	.endif
	mov ebx, eax
	.if (![ebx].MMIOOBJ.info.pchBuffer)
		invoke _ioproc, ebx, MMIOM_READ, pch, cch
		ret
	.endif
	mov dwTotal, 0
	mov edi, pch
	.while (cch)
		mov ecx, [ebx].MMIOOBJ.info.pchEndRead
		mov esi, [ebx].MMIOOBJ.info.pchNext
		sub ecx, esi
		.if (SDWORD ptr ecx <= 0)
			.break .if ([ebx].MMIOOBJ.info.fccIOProc == FOURCC_MEM)
			invoke _curpos, ebx
			invoke _rebase, ebx, eax
			.if (eax)
				.break .if (dwTotal)
				or eax, -1
				ret
			.endif
			invoke _fill, ebx
			.if (eax == -1)
				.break .if (dwTotal)
				ret
			.endif
			.break .if (!eax)
			.continue
		.endif
		.if (ecx > cch)
			mov ecx, cch
		.endif
		sub cch, ecx
		add dwTotal, ecx
		add [ebx].MMIOOBJ.info.pchNext, ecx
		rep movsb
	.endw
	mov eax, dwTotal
	ret
	align 4

mmioRead endp

mmioWrite proc public uses ebx esi edi hmmio:DWORD, pch:ptr BYTE, cch:DWORD

local	dwTotal:DWORD

	invoke _getobj, hmmio
	.if (!eax)
		or eax, -1
		ret
	.endif
	mov ebx, eax
	.if (![ebx].MMIOOBJ.info.pchBuffer)
		invoke _ioproc, ebx, MMIOM_WRITE, pch, cch
		ret
	.endif
	mov dwTotal, 0
	mov esi, pch
	.while (cch)
		mov edi, [ebx].MMIOOBJ.info.pchNext
		mov ecx, [ebx].MMIOOBJ.info.pchEndWrite
		sub ecx, edi
		.if (SDWORD ptr ecx <= 0)
			.break .if ([ebx].MMIOOBJ.info.fccIOProc == FOURCC_MEM)
			invoke _curpos, ebx
			invoke _rebase, ebx, eax
			.if (eax)
				.break .if (dwTotal)
				or eax, -1
				ret
			.endif
			.continue
		.endif
		.if (ecx > cch)
			mov ecx, cch
		.endif
		sub cch, ecx
		add dwTotal, ecx
		rep movsb
		mov [ebx].MMIOOBJ.info.pchNext, edi
		.if (edi > [ebx].MMIOOBJ.info.pchEndRead)
			mov [ebx].MMIOOBJ.info.pchEndRead, edi
		.endif
		or [ebx].MMIOOBJ.info.dwFlags, MMIO_DIRTY
	.endw
	mov eax, dwTotal
	ret
	align 4

mmioWrite endp

mmioSeek proc public uses ebx hmmio:DWORD, lOffset:SDWORD, iOrigin:DWORD

	invoke _getobj, hmmio
	.if (!eax)
		or eax, -1
		ret
	.endif
	mov ebx, eax
	.if (![ebx].MMIOOBJ.info.pchBuffer)
		invoke _ioproc, ebx, MMIOM_SEEK, lOffset, iOrigin
		jmp exit
	.endif
	mov eax, iOrigin
	.if (eax == SEEK_SET)
		mov eax, lOffset
	.elseif (eax == SEEK_CUR)
		invoke _curpos, ebx
		add eax, lOffset
	.elseif (eax == SEEK_END)
		.if ([ebx].MMIOOBJ.info.fccIOProc == FOURCC_MEM)
			mov eax, [ebx].MMIOOBJ.info.pchEndRead
			sub eax, [ebx].MMIOOBJ.info.pchBuffer
		.else
			invoke _flush, ebx
			.if (eax)
				or eax, -1
				jmp exit
			.endif
			invoke _ioproc, ebx, MMIOM_SEEK, 0, SEEK_END
			cmp eax, -1
			jz exit
		.endif
		add eax, lOffset
	.else
		or eax, -1
		jmp exit
	.endif
	.if (SDWORD ptr eax < 0)
		or eax, -1
		jmp exit
	.endif
;--- inside the valid part of the buffer?
	mov edx, eax
	sub edx, [ebx].MMIOOBJ.info.lBufOffset
	jc outside
	mov ecx, [ebx].MMIOOBJ.info.pchEndRead
	.if ([ebx].MMIOOBJ.info.fccIOProc == FOURCC_MEM)
		mov ecx, [ebx].MMIOOBJ.info.pchEndWrite
	.endif
	sub ecx, [ebx].MMIOOBJ.info.pchBuffer
	cmp edx, ecx
	ja outside
	add edx, [ebx].MMIOOBJ.info.pchBuffer
	mov [ebx].MMIOOBJ.info.pchNext, edx
	.if (edx > [ebx].MMIOOBJ.info.pchEndRead)	;memory file only
		mov [ebx].MMIOOBJ.info.pchEndRead, edx
	.endif
	jmp exit
outside:
	.if ([ebx].MMIOOBJ.info.fccIOProc == FOURCC_MEM)
		or eax, -1
		jmp exit
	.endif
	push eax
	invoke _rebase, ebx, eax
	mov ecx, eax
	pop eax
	.if (ecx)
		or eax, -1
	.endif
exit:
	@strace <"mmioSeek(", hmmio, ", ", lOffset, ", ", iOrigin, ")=", eax>
	ret
	align 4

mmioSeek endp

mmioGetInfo proc public uses esi edi hmmio:DWORD, lpmmioinfo:ptr MMIOINFO, wFlags:DWORD

	invoke _getobj, hmmio
	.if (!eax)
		mov eax, MMSYSERR_INVALHANDLE
		ret
	.endif
	mov esi, eax
	mov edi, lpmmioinfo
	mov ecx, sizeof MMIOINFO / 4
	rep movsd
	xor eax, eax
	ret
	align 4

mmioGetInfo endp

mmioSetInfo proc public hmmio:DWORD, lpmmioinfo:ptr MMIOINFO, wFlags:DWORD

	invoke _getobj, hmmio
	.if (!eax)
		mov eax, MMSYSERR_INVALHANDLE
		ret
	.endif
	mov edx, lpmmioinfo
	mov ecx, [edx].MMIOINFO.pchNext
	mov [eax].MMIOOBJ.info.pchNext, ecx
	mov ecx, [edx].MMIOINFO.pchEndRead
	mov [eax].MMIOOBJ.info.pchEndRead, ecx
	mov ecx, [edx].MMIOINFO.adwInfo[0*4]
	mov [eax].MMIOOBJ.info.adwInfo[0*4], ecx
	mov ecx, [edx].MMIOINFO.adwInfo[1*4]
	mov [eax].MMIOOBJ.info.adwInfo[1*4], ecx
	mov ecx, [edx].MMIOINFO.adwInfo[2*4]
	mov [eax].MMIOOBJ.info.adwInfo[2*4], ecx
	.if ([edx].MMIOINFO.dwFlags & MMIO_DIRTY)
		or [eax].MMIOOBJ.info.dwFlags, MMIO_DIRTY
		mov ecx, [eax].MMIOOBJ.info.pchNext
		.if (ecx > [eax].MMIOOBJ.info.pchEndRead)
			mov [eax].MMIOOBJ.info.pchEndRead, ecx
		.endif
	.endif
	xor eax, eax
	ret
	align 4

mmioSetInfo endp

;--- write the buffer (MMIO_WRITE) and/or read the next part of the file (MMIO_READ)

mmioAdvance proc public uses ebx hmmio:DWORD, lpmmioinfo:ptr MMIOINFO, wFlags:DWORD

	invoke _getobj, hmmio
	.if (!eax)
		mov eax, MMSYSERR_INVALHANDLE
		ret
	.endif
	mov ebx, eax
	.if (![ebx].MMIOOBJ.info.pchBuffer)
		mov eax, MMIOERR_UNBUFFERED
		ret
	.endif
	.if (lpmmioinfo)
		invoke mmioSetInfo, ebx, lpmmioinfo, 0
	.endif
	.if ([ebx].MMIOOBJ.info.fccIOProc == FOURCC_MEM)
		xor eax, eax
		.if (wFlags == MMIO_WRITE)
			mov eax, MMIOERR_CANNOTEXPAND
		.endif
		jmp exit
	.endif
	invoke _curpos, ebx
	invoke _rebase, ebx, eax
	.if (eax)
		jmp exit
	.endif
	.if (wFlags == MMIO_READ)
		invoke _fill, ebx
		.if (eax == -1)
			mov eax, MMIOERR_CANNOTREAD
			jmp exit
		.endif
	.endif
	xor eax, eax
exit:
	.if (lpmmioinfo)
		push eax
		invoke mmioGetInfo, ebx, lpmmioinfo, 0
		pop eax
	.endif
	@strace <"mmioAdvance(", hmmio, ", ", lpmmioinfo, ", ", wFlags, ")=", eax>
	ret
	align 4

mmioAdvance endp

mmioFlush proc public uses ebx hmmio:DWORD, fuFlush:DWORD

	invoke _getobj, hmmio
	.if (!eax)
		mov eax, MMSYSERR_INVALHANDLE
		ret
	.endif
	mov ebx, eax
	.if (fuFlush & MMIO_EMPTYBUF)
		invoke _curpos, ebx
		invoke _rebase, ebx, eax
	.else
		invoke _flush, ebx
	.endif
	ret
	align 4

mmioFlush endp

mmioSetBuffer proc public uses ebx hmmio:DWORD, pchBuffer:ptr BYTE, cchBuffer:DWORD, fuBuffer:DWORD

	invoke _getobj, hmmio
	.if (!eax)
		mov eax, MMSYSERR_INVALHANDLE
		ret
	.endif
	mov ebx, eax
	.if ([ebx].MMIOOBJ.info.fccIOProc == FOURCC_MEM)
		mov eax, MMIOERR_CANNOTEXPAND
		ret
	.endif
	invoke _flush, ebx
	.if (eax)
		ret
	.endif
	invoke _setbuffer, ebx, pchBuffer, cchBuffer
	.if ((!eax) && (![ebx].MMIOOBJ.info.pchBuffer))
;--- unbuffered: the disk position must be the current position
		mov eax, [ebx].MMIOOBJ.info.lBufOffset
		.if (eax != [ebx].MMIOOBJ.info.lDiskOffset)
			invoke _ioproc, ebx, MMIOM_SEEK, eax, SEEK_SET
		.endif
		xor eax, eax
	.endif
	@strace <"mmioSetBuffer(", hmmio, ", ", pchBuffer, ", ", cchBuffer, ", ", fuBuffer, ")=", eax>
	ret
	align 4

mmioSetBuffer endp

mmioSendMessage proc public hmmio:DWORD, uMsg:DWORD, lParam1:DWORD, lParam2:DWORD

	invoke _getobj, hmmio
	.if (!eax)
		mov eax, MMSYSERR_INVALHANDLE
		ret
	.endif
	invoke _ioproc, eax, uMsg, lParam1, lParam2
	ret
	align 4

mmioSendMessage endp

mmioStringToFOURCCA proc public sz:ptr BYTE, uFlags:DWORD

local	fcc:DWORD

	mov fcc, '    '
	xor ecx, ecx
	mov edx, sz
	.while (ecx < 4)
		mov al, [edx+ecx]
		.break .if (!al)
		.if ((uFlags & MMIO_TOUPPER) && (al >= 'a') && (al <= 'z'))
			sub al, 'a' - 'A'
		.endif
		mov byte ptr fcc[ecx], al
		inc ecx
	.endw
	mov eax, fcc
	ret
	align 4

mmioStringToFOURCCA endp

mmioStringToFOURCCW proc public sz:ptr WORD, uFlags:DWORD

local	szA[8]:BYTE

	mov edx, sz
	xor ecx, ecx
	.while (ecx < 4)
		mov ax, [edx+ecx*2]
		mov szA[ecx], al
		.break .if (!ax)
		inc ecx
	.endw
	mov szA[ecx], 0
	invoke mmioStringToFOURCCA, addr szA, uFlags
	ret
	align 4

mmioStringToFOURCCW endp

mmioInstallIOProcA proc public uses ebx fccIOProc:DWORD, pIOProc:DWORD, dwFlags:DWORD

	mov eax, fccIOProc
	mov ebx, offset g_IOProcs
	mov ecx, ?MAXPROCS
	.if (dwFlags & MMIO_INSTALLPROC)
		.while (ecx)
			.if (!dword ptr [ebx+4])
				mov [ebx], eax
				mov eax, pIOProc
				mov [ebx+4], eax
				jmp exit
			.endif
			add ebx, 8
			dec ecx
		.endw
		xor eax, eax
	.elseif (dwFlags & MMIO_REMOVEPROC)
		.while (ecx)
			.if ((eax == [ebx]) && (dword ptr [ebx+4]))
				mov edx, [ebx+4]
				.if ((!pIOProc) || (edx == pIOProc))
					mov dword ptr [ebx+4], 0
					mov eax, edx
					jmp exit
				.endif
			.endif
			add ebx, 8
			dec ecx
		.endw
		xor eax, eax
	.elseif (dwFlags & MMIO_FINDPROC)
		invoke _findproc, eax
	.else
		xor eax, eax
	.endif
exit:
	@strace <"mmioInstallIOProcA(", fccIOProc, ", ", pIOProc, ", ", dwFlags, ")=", eax>
	ret
	align 4

mmioInstallIOProcA endp

mmioInstallIOProcW proc public fccIOProc:DWORD, pIOProc:DWORD, dwFlags:DWORD

	invoke mmioInstallIOProcA, fccIOProc, pIOProc, dwFlags
	ret
	align 4

mmioInstallIOProcW endp

mmioRenameA proc public szFilename:ptr BYTE, szNewFilename:ptr BYTE, lpmmioinfo:ptr MMIOINFO, dwRenameFlags:DWORD

local	info:MMIOINFO

	invoke RtlZeroMemory, addr info, sizeof MMIOINFO
	mov edx, lpmmioinfo
	.if (edx)
		invoke RtlMoveMemory, addr info, edx, sizeof MMIOINFO
	.endif
	.if (!info.pIOProc)
		mov eax, info.fccIOProc
		.if (!eax)
			invoke _fccfromname, szFilename
			.if (!eax)
				mov eax, FOURCC_DOS
			.endif
		.endif
		invoke _findproc, eax
		.if (!eax)
			mov eax, MMIOERR_INVALIDFILE
			ret
		.endif
		mov info.pIOProc, eax
	.endif
	push szNewFilename
	push szFilename
	push MMIOM_RENAME
	lea eax, info
	push eax
	call info.pIOProc
	@strace <"mmioRenameA(", &szFilename, ", ", &szNewFilename, ", ", lpmmioinfo, ", ", dwRenameFlags, ")=", eax>
	ret
	align 4

mmioRenameA endp

mmioRenameW proc public szFilename:ptr WORD, szNewFilename:ptr WORD, lpmmioinfo:ptr MMIOINFO, dwRenameFlags:DWORD

local	szOld[MAX_PATH]:BYTE
local	szNew[MAX_PATH]:BYTE

	invoke WideCharToMultiByte, CP_ACP, 0, szFilename, -1, addr szOld, MAX_PATH, 0, 0
	mov szOld[MAX_PATH-1], 0
	invoke WideCharToMultiByte, CP_ACP, 0, szNewFilename, -1, addr szNew, MAX_PATH, 0, 0
	mov szNew[MAX_PATH-1], 0
	invoke mmioRenameA, addr szOld, addr szNew, lpmmioinfo, dwRenameFlags
	ret
	align 4

mmioRenameW endp

;--- RIFF chunks

mmioCreateChunk proc public uses ebx esi hmmio:DWORD, lpck:ptr MMCKINFO, wFlags:DWORD

local	dwPos:DWORD

	mov esi, lpck
	invoke mmioSeek, hmmio, 0, SEEK_CUR
	.if (eax == -1)
		mov eax, MMIOERR_CANNOTSEEK
		jmp exit
	.endif
	mov dwPos, eax
	mov ebx, 8
	.if (wFlags & MMIO_CREATERIFF)
		mov [esi].MMCKINFO.ckid, FOURCC_RIFF
		mov ebx, 12
	.elseif (wFlags & MMIO_CREATELIST)
		mov [esi].MMCKINFO.ckid, FOURCC_LIST
		mov ebx, 12
	.endif
	mov eax, dwPos
	add eax, 8
	mov [esi].MMCKINFO.dwDataOffset, eax
	invoke mmioWrite, hmmio, esi, ebx		;ckid, cksize [, fccType]
	.if (eax != ebx)
		mov eax, MMIOERR_CANNOTWRITE
		jmp exit
	.endif
	mov [esi].MMCKINFO.dwFlags, MMIO_DIRTY
	xor eax, eax
exit:
	@strace <"mmioCreateChunk(", hmmio, ", ", lpck, ", ", wFlags, ")=", eax>
	ret
	align 4

mmioCreateChunk endp

mmioAscend proc public uses ebx esi hmmio:DWORD, lpck:ptr MMCKINFO, wFlags:DWORD

local	dwSize:DWORD
local	bPad:BYTE

	mov esi, lpck
	.if ([esi].MMCKINFO.dwFlags & MMIO_DIRTY)
		invoke mmioSeek, hmmio, 0, SEEK_CUR
		cmp eax, -1
		jz errseek
		mov ebx, eax
		sub eax, [esi].MMCKINFO.dwDataOffset
		jc errseek
		.if (eax != [esi].MMCKINFO.cksize)
			mov [esi].MMCKINFO.cksize, eax
			mov dwSize, eax
			mov eax, [esi].MMCKINFO.dwDataOffset
			sub eax, 4
			invoke mmioSeek, hmmio, eax, SEEK_SET
			cmp eax, -1
			jz errseek
			invoke mmioWrite, hmmio, addr dwSize, 4
			cmp eax, 4
			jnz errwrite
			invoke mmioSeek, hmmio, ebx, SEEK_SET
			cmp eax, -1
			jz errseek
		.endif
		and [esi].MMCKINFO.dwFlags, not MMIO_DIRTY
;--- odd size: write the pad byte
		.if ([esi].MMCKINFO.cksize & 1)
			mov bPad, 0
			invoke mmioWrite, hmmio, addr bPad, 1
			cmp eax, 1
			jnz errwrite
		.endif
	.else
		mov eax, [esi].MMCKINFO.cksize
		inc eax
		and al, 0FEh
		add eax, [esi].MMCKINFO.dwDataOffset
		invoke mmioSeek, hmmio, eax, SEEK_SET
		cmp eax, -1
		jz errseek
	.endif
	xor eax, eax
exit:
	@strace <"mmioAscend(", hmmio, ", ", lpck, ", ", wFlags, ")=", eax>
	ret
errseek:
	mov eax, MMIOERR_CANNOTSEEK
	jmp exit
errwrite:
	mov eax, MMIOERR_CANNOTWRITE
	jmp exit
	align 4

mmioAscend endp

mmioDescend proc public uses ebx esi edi hmmio:DWORD, lpck:ptr MMCKINFO, lpckParent:ptr MMCKINFO, wFlags:DWORD

local	dwEnd:DWORD
local	dwPos:DWORD
local	ckid:DWORD
local	fccType:DWORD
local	ck:MMCKINFO

	mov esi, lpck
	mov eax, [esi].MMCKINFO.ckid
	mov ecx, [esi].MMCKINFO.fccType
	mov ckid, eax
	mov fccType, ecx
	.if (wFlags & MMIO_FINDRIFF)
		mov ckid, FOURCC_RIFF
	.elseif (wFlags & MMIO_FINDLIST)
		mov ckid, FOURCC_LIST
	.endif
	or dwEnd, -1
	mov edx, lpckParent
	.if (edx)
		mov eax, [edx].MMCKINFO.dwDataOffset
		add eax, [edx].MMCKINFO.cksize
		mov dwEnd, eax
	.endif
	.while (1)
		invoke mmioSeek, hmmio, 0, SEEK_CUR
		cmp eax, -1
		jz notfound
		mov dwPos, eax
		add eax, 8
		jc notfound
		cmp eax, dwEnd
		ja notfound
		mov ck.dwDataOffset, eax
		invoke mmioRead, hmmio, addr ck.ckid, 8
		cmp eax, 8
		jnz notfound
		mov ck.fccType, 0
		mov eax, ck.ckid
		.if ((eax == FOURCC_RIFF) || (eax == FOURCC_LIST))
			invoke mmioRead, hmmio, addr ck.fccType, 4
			cmp eax, 4
			jnz notfound
		.endif
		.if (wFlags & (MMIO_FINDCHUNK or MMIO_FINDRIFF or MMIO_FINDLIST))
			mov eax, ck.ckid
			.if (eax == ckid)
				.break .if (!(wFlags & (MMIO_FINDRIFF or MMIO_FINDLIST)))
				mov eax, ck.fccType
				.break .if (eax == fccType)
			.endif
		.else
			.break
		.endif
;--- skip this chunk
		mov eax, ck.cksize
		inc eax
		and al, 0FEh
		add eax, ck.dwDataOffset
		invoke mmioSeek, hmmio, eax, SEEK_SET
		cmp eax, -1
		jz notfound
	.endw
	mov eax, ck.ckid
	mov ecx, ck.cksize
	mov edx, ck.fccType
	mov [esi].MMCKINFO.ckid, eax
	mov [esi].MMCKINFO.cksize, ecx
	mov [esi].MMCKINFO.fccType, edx
	mov eax, ck.dwDataOffset
	mov [esi].MMCKINFO.dwDataOffset, eax
	mov [esi].MMCKINFO.dwFlags, 0
	xor eax, eax
exit:
	@strace <"mmioDescend(", hmmio, ", ", lpck, ", ", lpckParent, ", ", wFlags, ")=", eax>
	ret
notfound:
	mov eax, MMIOERR_CHUNKNOTFOUND
	jmp exit
	align 4

mmioDescend endp

	end
