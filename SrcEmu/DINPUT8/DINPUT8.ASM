
;--- DINPUT8.DLL: DirectInput8Create() on top of HX's DINPUT.DLL.
;--- IDirectInput8 starts with the same methods as IDirectInput7 (QueryInterface, AddRef, Release, CreateDevice,
;--- EnumDevices, GetDeviceStatus, RunControlPanel, Initialize), and so do its devices up to GetDeviceState, SetDataFormat,
;--- Acquire...: programs that only read keyboard/mouse work with the DirectInput 7 objects of DINPUT.DLL.

	.386
if ?FLAT
	.MODEL FLAT, stdcall
else
	.MODEL SMALL, stdcall
endif
	option casemap:none
	option proc:private

	include windef.inc
	include winbase.inc
	include macros.inc

DirectInputCreateA proto stdcall :ptr, :DWORD, :ptr dword, :ptr

	.CODE

DirectInput8Create proc public hInst:DWORD, dwVersion:DWORD, riidltf:ptr, ppvOut:ptr dword, punkOuter:ptr

	invoke DirectInputCreateA, NULL, 0700h, ppvOut, punkOuter
	@strace <"DirectInput8Create(", hInst, ", ", dwVersion, ", ", riidltf, ", ", ppvOut, ", ", punkOuter, ")=", eax>
	ret
	align 4

DirectInput8Create endp

	END
