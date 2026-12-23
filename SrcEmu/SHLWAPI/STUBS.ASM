
;--- SHLWAPI path functions (the official HX package only ships a dummy with 4 exports)

	.386
if ?FLAT
	.MODEL FLAT, stdcall
else
	.MODEL SMALL, stdcall
endif
	option casemap:none
	option proc:private

	include winbase.inc
	include macros.inc

	.CODE

;--- a path separator in the last component search: backslash, slash or colon

PathFindFileNameA proc public uses esi pszPath:ptr BYTE

	mov eax, pszPath
	mov esi, eax
	test esi, esi
	jz done
nextc:
	mov dl, [esi]
	test dl, dl
	jz done
	inc esi
	cmp dl, 5Ch
	jz sep
	cmp dl, 2Fh
	jz sep
	cmp dl, 3Ah
	jnz nextc
sep:
	mov dl, [esi]
	test dl, dl
	jz done
	cmp dl, 5Ch
	jz nextc
	cmp dl, 2Fh
	jz nextc
	mov eax, esi
	jmp nextc
done:
	@strace <"PathFindFileNameA(", pszPath, ")=", eax>
	ret
	align 4

PathFindFileNameA endp

PathFindFileNameW proc public uses esi pszPath:ptr WORD

	mov eax, pszPath
	mov esi, eax
	test esi, esi
	jz done
nextc:
	mov dx, [esi]
	test dx, dx
	jz done
	add esi, 2
	cmp dx, 5Ch
	jz sep
	cmp dx, 2Fh
	jz sep
	cmp dx, 3Ah
	jnz nextc
sep:
	mov dx, [esi]
	test dx, dx
	jz done
	cmp dx, 5Ch
	jz nextc
	cmp dx, 2Fh
	jz nextc
	mov eax, esi
	jmp nextc
done:
	@strace <"PathFindFileNameW(", pszPath, ")=", eax>
	ret
	align 4

PathFindFileNameW endp

;--- PathCombineA: dir + "\" + file; an absolute file name (\x or X:) is used alone

PathCombineA proc public uses esi edi pszDest:ptr BYTE, pszDir:ptr BYTE, pszFile:ptr BYTE

	mov edi, pszDest
	test edi, edi
	jz fail
	mov esi, pszFile
	test esi, esi
	jz nofile
	cmp byte ptr [esi], 0
	jz nofile
	cmp byte ptr [esi], 5Ch
	jz useboth_abs
	cmp byte ptr [esi+1], 3Ah
	jz useboth_abs
	mov ecx, pszDir
	test ecx, ecx
	jz useboth_abs
	cmp byte ptr [ecx], 0
	jz useboth_abs
	cmp ecx, edi
	jz @F
	invoke lstrcpyA, edi, ecx
@@:
	invoke lstrlenA, edi
	test eax, eax
	jz @F
	cmp byte ptr [edi+eax-1], 5Ch
	jz @F
	mov word ptr [edi+eax], 5Ch		;"\" + 0
@@:
	invoke lstrcatA, edi, esi
	jmp ok
useboth_abs:
	cmp esi, edi
	jz ok
	invoke lstrcpyA, edi, esi
	jmp ok
nofile:
	mov ecx, pszDir
	test ecx, ecx
	jz empty
	cmp ecx, edi
	jz ok
	invoke lstrcpyA, edi, ecx
	jmp ok
empty:
	mov byte ptr [edi], 0
ok:
	mov eax, edi
	jmp done
fail:
	xor eax, eax
done:
	@strace <"PathCombineA(", pszDest, ", ", pszDir, ", ", pszFile, ")=", eax>
	ret
	align 4

PathCombineA endp

PathAppendW proc public uses esi pszPath:ptr WORD, pszMore:ptr WORD

	mov esi, pszPath
	test esi, esi
	jz fail
	invoke lstrlenW, esi
	test eax, eax
	jz @F
	cmp word ptr [esi+eax*2-2], 5Ch
	jz @F
	mov dword ptr [esi+eax*2], 5Ch	;"\" + 0 (WORD)
@@:
	mov ecx, pszMore
	test ecx, ecx
	jz ok
@@:
	cmp word ptr [ecx], 5Ch			;skip leading backslashes of the appended part
	jnz @F
	add ecx, 2
	jmp @B
@@:
	invoke lstrcatW, esi, ecx
ok:
	mov eax, 1
	jmp done
fail:
	xor eax, eax
done:
	@strace <"PathAppendW(", pszPath, ", ", pszMore, ")=", eax>
	ret
	align 4

PathAppendW endp

PathIsDirectoryA proc public pszPath:ptr BYTE

	xor eax, eax
	cmp pszPath, 0
	jz done
	invoke GetFileAttributesA, pszPath
	cmp eax, -1
	jz zero
	and eax, FILE_ATTRIBUTE_DIRECTORY
	jmp done
zero:
	xor eax, eax
done:
	@strace <"PathIsDirectoryA(", pszPath, ")=", eax>
	ret
	align 4

PathIsDirectoryA endp

;--- the position of the last "." in the last component, or 0

_FindExt proc stdcall uses esi pszPath:ptr BYTE

	invoke PathFindFileNameA, pszPath
	mov esi, eax
	xor eax, eax
	test esi, esi
	jz done
@@:
	mov dl, [esi]
	test dl, dl
	jz done
	cmp dl, 2Eh
	jnz @F
	mov eax, esi
@@:
	inc esi
	jmp @B
done:
	ret
	align 4

_FindExt endp

PathAddExtensionA proc public uses esi pszPath:ptr BYTE, pszExt:ptr BYTE

	xor eax, eax
	cmp pszPath, 0
	jz done
	invoke _FindExt, pszPath
	test eax, eax
	jnz fail			;already has an extension
	mov esi, pszExt
	test esi, esi
	jnz @F
	mov esi, CStr(".exe")
@@:
	invoke lstrcatA, pszPath, esi
	mov eax, 1
	jmp done
fail:
	xor eax, eax
done:
	@strace <"PathAddExtensionA(", pszPath, ", ", pszExt, ")=", eax>
	ret
	align 4

PathAddExtensionA endp

PathRemoveExtensionA proc public pszPath:ptr BYTE

	cmp pszPath, 0
	jz done
	invoke _FindExt, pszPath
	test eax, eax
	jz done
	mov byte ptr [eax], 0
done:
	@strace <"PathRemoveExtensionA(", pszPath, ")">
	ret
	align 4

PathRemoveExtensionA endp

UrlIsW proc public pszUrl:ptr WORD, UrlIs:dword

	xor eax, eax
	@strace <"UrlIsW(", pszUrl, ", ", UrlIs, ")=", eax>
	ret
	align 4

UrlIsW endp

	end
