
;--- MaskBlt: just calls BitBlt; PlgBlt

        .386
if ?FLAT
        .MODEL FLAT, stdcall
else
        .MODEL SMALL, stdcall
endif
		option casemap:none
        option proc:private

        include winbase.inc
        include wingdi.inc
        include dgdi32.inc
        include macros.inc

StretchBlt proto :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD
GetPixel proto :DWORD, :DWORD, :DWORD

        .CODE

MaskBlt proc public hdcDest:DWORD, dwXDest:DWORD, dwYDest:DWORD, nWidth:DWORD, nHeight:DWORD,
				hdcSrc:DWORD, dwXSrc:DWORD, dwYSrc:DWORD, hbmMask:DWORD, 
                xMask:dword, yMask:dword, dwRop:DWORD

		invoke BitBlt, hdcDest, dwXDest, dwYDest, nWidth, nHeight,\
        	hdcSrc, dwXSrc, dwYSrc, dwRop
		@strace	<"MaskBlt(", hdcDest, ", ", dwXDest, ", ", dwYDest, ", ", nWidth, ", ", nHeight, ", ", hdcSrc, ", ", dwXSrc, ", ", dwYSrc, ", ", hbmMask, ", ", xMask, ", ", yMask, ", ", dwRop, ")=", eax>
		ret
        
MaskBlt endp

;--- PlgBlt: source rectangle mapped onto the parallelogram lpPoint[0..2] (upper-left,
;--- upper-right, lower-left). Axis-aligned: StretchBlt; else nearest pixel by inverse
;--- mapping, pixel by pixel (slow). The mask is ignored.

PlgBlt proc public uses ebx esi edi hdcDest:DWORD, lpPoint:ptr POINT, hdcSrc:DWORD,
				nXSrc:DWORD, nYSrc:DWORD, nWidth:DWORD, nHeight:DWORD,
				hbmMask:DWORD, xMask:DWORD, yMask:DWORD

local	vAx:DWORD, vAy:DWORD, vBx:DWORD, vBy:DWORD, det:DWORD
local	xmin:DWORD, xmax:DWORD, ymin:DWORD, ymax:DWORD, x:DWORD, y:DWORD, su:DWORD

		xor eax, eax
		mov esi, lpPoint
		and esi, esi
		jz exit
		cmp nWidth, 0
		jle exit
		cmp nHeight, 0
		jle exit
		mov eax, [esi+8]
		sub eax, [esi+0]
		mov vAx, eax
		mov eax, [esi+12]
		sub eax, [esi+4]
		mov vAy, eax
		mov eax, [esi+16]
		sub eax, [esi+0]
		mov vBx, eax
		mov eax, [esi+20]
		sub eax, [esi+4]
		mov vBy, eax
		.if ((!vAy) && (!vBx))
			invoke StretchBlt, hdcDest, [esi+0], [esi+4], vAx, vBy,\
				hdcSrc, nXSrc, nYSrc, nWidth, nHeight, SRCCOPY
			jmp exit
		.endif
		mov eax, vAx
		imul vBy
		mov ecx, eax
		mov eax, vAy
		imul vBx
		sub ecx, eax
		mov det, ecx
		xor eax, eax
		and ecx, ecx
		jz exit
;--- bounding box of P0, P1, P2, P1+P2-P0
		mov eax, [esi+0]
		mov xmin, eax
		mov xmax, eax
		mov eax, [esi+4]
		mov ymin, eax
		mov ymax, eax
		mov ecx, 3
		mov edi, esi
		.while (ecx)
			.if (ecx == 1)
				mov eax, [esi+8]
				add eax, vBx
				mov edx, [esi+12]
				add edx, vBy
			.else
				add edi, 8
				mov eax, [edi+0]
				mov edx, [edi+4]
			.endif
			.if (SDWORD ptr eax < SDWORD ptr xmin)
				mov xmin, eax
			.endif
			.if (SDWORD ptr eax > SDWORD ptr xmax)
				mov xmax, eax
			.endif
			.if (SDWORD ptr edx < SDWORD ptr ymin)
				mov ymin, edx
			.endif
			.if (SDWORD ptr edx > SDWORD ptr ymax)
				mov ymax, edx
			.endif
			dec ecx
		.endw
		mov eax, ymin
		mov y, eax
		.while (1)
			mov eax, y
			cmp eax, ymax
			jge done
			mov eax, xmin
			mov x, eax
			.while (1)
				mov eax, x
				cmp eax, xmax
				jge nextrow
;--- su = ((x-x0)*By - (y-y0)*Bx) * nWidth / det
				mov ebx, x
				sub ebx, [esi+0]
				mov edi, y
				sub edi, [esi+4]
				mov eax, ebx
				imul vBy
				mov ecx, eax
				mov eax, edi
				imul vBx
				sub ecx, eax
				mov eax, ecx
				imul nWidth
				idiv det
				cmp eax, 0
				jl nextpix
				cmp eax, nWidth
				jge nextpix
				mov su, eax
;--- sv = (Ax*(y-y0) - Ay*(x-x0)) * nHeight / det
				mov eax, edi
				imul vAx
				mov ecx, eax
				mov eax, ebx
				imul vAy
				sub ecx, eax
				mov eax, ecx
				imul nHeight
				idiv det
				cmp eax, 0
				jl nextpix
				cmp eax, nHeight
				jge nextpix
				add eax, nYSrc
				mov ecx, su
				add ecx, nXSrc
				invoke GetPixel, hdcSrc, ecx, eax
				.if (eax != CLR_INVALID)
					invoke SetPixel, hdcDest, x, y, eax
				.endif
nextpix:
				inc x
			.endw
nextrow:
			inc y
		.endw
done:
		mov eax, 1
exit:
		@strace	<"PlgBlt(", hdcDest, ", ", lpPoint, ", ", hdcSrc, ", ", nXSrc, ", ", nYSrc, ", ", nWidth, ", ", nHeight, ", ", hbmMask, ")=", eax>
		ret

PlgBlt endp

		end
