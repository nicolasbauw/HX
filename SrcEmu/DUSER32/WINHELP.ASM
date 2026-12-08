
        .386
if ?FLAT
        .MODEL FLAT, stdcall
else
        .MODEL SMALL, stdcall
endif

		option proc:private
        option casemap:none

        include winbase.inc
        include macros.inc

        .CODE

WinHelpA proc public hWnd:DWORD, lpszHelp:ptr BYTE, uCommand:DWORD, dwData:DWORD

		xor eax, eax
		@strace <"WinHelpA(", hWnd, ", ", lpszHelp, ", ", uCommand, ", ", dwData, ")=", eax, " *** unsupp ***">
        ret

WinHelpA endp

WinHelpW proc public hWnd:DWORD, lpszHelp:ptr WORD, uCommand:DWORD, dwData:DWORD

		xor eax, eax
		@strace <"WinHelpW(", hWnd, ", ", lpszHelp, ", ", uCommand, ", ", dwData, ")=", eax, " *** unsupp ***">
        ret

WinHelpW endp

;--- context help ids: no help under HX; MFC42 6.0 (VC6) imports SetWindowContextHelpId

SetWindowContextHelpId proc public hWnd:DWORD, dwContextHelpId:DWORD

		@mov eax, 1
		@strace <"SetWindowContextHelpId(", hWnd, ", ", dwContextHelpId, ")=", eax>
        ret

SetWindowContextHelpId endp

GetWindowContextHelpId proc public hWnd:DWORD

		xor eax, eax
		@strace <"GetWindowContextHelpId(", hWnd, ")=", eax>
        ret

GetWindowContextHelpId endp


        end

