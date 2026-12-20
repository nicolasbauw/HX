
        .386
if ?FLAT
        .MODEL FLAT, stdcall
else
        .MODEL SMALL, stdcall
endif
		option casemap:none
        option proc:private

        include winbase.inc
        include winuser.inc
        include macros.inc

        .CODE

;--- ExtractIconA: icon nIconIndex (0, 1...: order of the RT_GROUP_ICON resources; negative: the
;--- resource id -nIconIndex; -1: number of icons) of a module or program file. The file is the
;--- module itself if it is loaded, else it is loaded (HX has no data-file load: LoadLibraryEx
;--- ignores LOAD_LIBRARY_AS_DATAFILE) and stays loaded, since an HX icon "handle" is the address
;--- of its resource data. The icon is made by LoadIconA of USER32 (resolved at run time: this DLL
;--- does not import USER32). Returns 0 if there is no such icon, 1 for a file that is not a module.
;--- Kolor's demos (china, herbst 77) show "no icon." for each plugin DLL without it.

LoadLibraryExA proto stdcall :ptr BYTE, :dword, :dword

EXTRSTATE struct
dwIndex		dd ?	;icon looked for
dwCount		dd ?	;icons seen
lpName		dd ?	;name of the icon found (an id, or szName)
szName		db 64 dup (?)	;a string name is only valid during the callback
EXTRSTATE ends

enumproc proc hModule:dword, lpszType:dword, lpszName:dword, lParam:dword
		mov ecx, lParam
		mov eax, [ecx].EXTRSTATE.dwCount
		inc [ecx].EXTRSTATE.dwCount
		.if (eax == [ecx].EXTRSTATE.dwIndex)
			mov eax, lpszName
			.if (eax >= 10000h)
				lea edx, [ecx].EXTRSTATE.szName
				push edx
				invoke lstrcpynA, edx, eax, sizeof EXTRSTATE.szName
				pop eax
				mov ecx, lParam
			.endif
			mov [ecx].EXTRSTATE.lpName, eax
			xor eax, eax		;found: stop
		.else
			@mov eax, 1
		.endif
		ret
		align 4
enumproc endp

ExtractIconA proc public uses ebx hInst:DWORD, lpszExeFileName:ptr BYTE, nIconIndex:dword

local	es_:EXTRSTATE

		invoke GetModuleHandleA, lpszExeFileName
		.if (!eax)
			invoke LoadLibraryExA, lpszExeFileName, 0, LOAD_LIBRARY_AS_DATAFILE
		.endif
		.if (!eax)
			mov eax, 1
			jmp exit
		.endif
		mov ebx, eax
		mov es_.dwCount, 0
		mov es_.lpName, 0
		mov eax, nIconIndex
		.if (sdword ptr eax >= 0)
			mov es_.dwIndex, eax
		.else
			mov es_.dwIndex, -1		;count them all
		.endif
		invoke EnumResourceNamesA, ebx, RT_GROUP_ICON, offset enumproc, addr es_
		mov eax, nIconIndex
		.if (eax == -1)
			mov eax, es_.dwCount
			jmp exit
		.endif
		.if (sdword ptr eax < 0)
			neg eax
			mov es_.lpName, eax
		.endif
ifdef _DEBUG
		mov ecx, es_.lpName
		.if (ecx >= 10000h)
			@strace <"ExtractIconA: icon ", &ecx, " of ", es_.dwCount>
		.else
			@strace <"ExtractIconA: icon ", ecx, " of ", es_.dwCount>
		.endif
endif
		xor eax, eax
		.if (es_.lpName)
			invoke GetModuleHandleA, CStr("USER32")
			.if (eax)
				invoke GetProcAddress, eax, CStr("LoadIconA")
				.if (eax)
					push es_.lpName
					push ebx
					call eax
				.endif
			.endif
		.endif
exit:
		@strace <"ExtractIconA(", hInst, ", ", lpszExeFileName, ", ", nIconIndex, ")=", eax>
		ret
        align 4
ExtractIconA endp

ExtractIconExA proc public lpszExeFileName:ptr BYTE, nIconIndex:dword, phIconLarge:ptr DWORD, phIconSmall:ptr DWORD, nIcons:DWORD

		xor eax, eax
		@strace <"ExtractIconExA(", lpszExeFileName, ", ", nIconIndex, ", ", phIconLarge, ", ", phIconSmall, ", ", nIcons, ")=", eax, " *** unsupp ***">                
		ret
        align 4
ExtractIconExA endp

		end
