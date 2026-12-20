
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
        
E_FAIL	equ 80004005h        
E_INVALIDARG equ 80070057h
TYPE_E_LIBNOTREGISTERED equ 8002801Dh

        .CODE

LoadTypeLib proc public pszwFile:ptr WORD, pITypeLib:ptr DWORD

		@trace <"LoadTypeLib *** unsupp ***",13,10>
		mov eax,E_FAIL
        ret

LoadTypeLib endp

LoadRegTypeLib proc public guid:ptr BYTE, wVerMajor:DWORD, wVerMinor:DWORD, lcid:DWORD, pptlib:ptr DWORD

;--- no registry of type libraries: none is registered
		mov ecx, pptlib
		.if (ecx)
			mov dword ptr [ecx], 0
		.endif
		@trace <"LoadRegTypeLib *** unsupp ***",13,10>
		mov eax,TYPE_E_LIBNOTREGISTERED
        ret

LoadRegTypeLib endp

RegisterTypeLib proc public ptlib:ptr, szFullPath:ptr WORD, szHelpDir:ptr WORD

;--- no registry of type libraries: nothing to record
		.if (ptlib && szFullPath)
			xor eax, eax
		.else
			mov eax, E_INVALIDARG
		.endif
		@trace <"RegisterTypeLib *** unsupp ***",13,10>
        ret

RegisterTypeLib endp

QueryPathOfRegTypeLib proc public guid:ptr BYTE, wVerMajor:DWORD, wVerMinor:DWORD, lcid:DWORD, lpbstrPathName:ptr DWORD

		@trace <"QueryPathOfRegTypeLib *** unsupp ***",13,10>
		mov eax,E_FAIL
        ret

QueryPathOfRegTypeLib endp

		end
