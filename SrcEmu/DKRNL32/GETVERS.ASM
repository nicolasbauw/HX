
	.386
if ?FLAT
	.MODEL FLAT, stdcall
else
	.MODEL SMALL, stdcall
endif
	option casemap:none
	option proc:private

;--- versions set in NTPROCS.ASM may differ!

?MAJVER	equ 4h		;4=win NT/win9x, 5=2K/XP
?MINVER	equ 0h
?BUILD	equ 2222

	include winbase.inc
	include dkrnl32.inc
	include macros.inc

	.CODE

GetVersion proc public

if ?NT
	mov eax,?MAJVER
else
;--- Windows 9x: bits 31 and 30 set (Windows 95 returns C3B60004h). Bit 31
;--- alone means Win32s: programs that test (v and C0000000h) == 80000000h
;--- then look for W32SKRNL.DLL (Lasse Rebong, Cubic Team & $een).
	mov eax,?MAJVER or 0C0000000h
endif
	@strace <"GetVersion()=", eax>
	ret
	align 4
GetVersion endp

GetVersionExA proc public pBuffer:ptr OSVERSIONINFO

	mov eax,pBuffer
	mov [eax].OSVERSIONINFO.dwMajorVersion,?MAJVER
	mov [eax].OSVERSIONINFO.dwMinorVersion,?MINVER
if ?NT
	mov [eax].OSVERSIONINFO.dwBuildNumber,?BUILD
	mov [eax].OSVERSIONINFO.dwPlatformId,VER_PLATFORM_WIN32_NT
else
	mov [eax].OSVERSIONINFO.dwBuildNumber,?BUILD + (?MAJVER shl 24) + (?MINVER shl 16)
	mov [eax].OSVERSIONINFO.dwPlatformId,VER_PLATFORM_WIN32_WINDOWS
endif
	mov [eax].OSVERSIONINFO.szCSDVersion, 0
	@strace <"GetVersionExA(", pBuffer, ")=", eax>
	ret
GetVersionExA endp

	end

