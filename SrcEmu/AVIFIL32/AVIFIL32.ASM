;--- AVIFIL32.DLL: the stubs of the AVI functions that are not implemented in C (avifile.c: reading AVI files, decoded
;--- frames; cinepak.c: Cinepak). Writing, editing and the clipboard answer AVIERR_UNSUPPORTED. HX has no AVIFIL32.DLL, and
;--- programs that only import it (to record a video on request: MADNESS by Orion, Takeover 99) did not even start.

		.386
		.MODEL FLAT, stdcall
		option casemap:none
		option proc:private

		.CODE

AVIFileInfo proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIFileInfo endp

AVIFileCreateStreamA proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIFileCreateStreamA endp

AVIFileCreateStreamW proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIFileCreateStreamW endp

AVIFileCreateStream proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIFileCreateStream endp

AVIFileWriteData proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
AVIFileWriteData endp

AVIFileReadData proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
AVIFileReadData endp

AVIFileEndRecord proc public a0:dword
		mov eax, 80044065h
		ret
AVIFileEndRecord endp

AVIStreamInfo proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIStreamInfo endp

AVIStreamSetFormat proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
AVIStreamSetFormat endp

AVIStreamWrite proc public a0:dword, a1:dword, a2:dword, a3:dword, a4:dword, a5:dword, a6:dword, a7:dword
		mov eax, 80044065h
		ret
AVIStreamWrite endp

AVIStreamReadData proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
AVIStreamReadData endp

AVIStreamWriteData proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
AVIStreamWriteData endp

AVIStreamOpenFromFile proc public a0:dword, a1:dword, a2:dword, a3:dword, a4:dword, a5:dword
		mov eax, 80044067h
		ret
AVIStreamOpenFromFile endp

AVIMakeCompressedStream proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
AVIMakeCompressedStream endp

AVISaveOptions proc public a0:dword, a1:dword, a2:dword, a3:dword, a4:dword
		xor eax, eax
		ret
AVISaveOptions endp

AVISaveOptionsFree proc public a0:dword, a1:dword
		xor eax, eax
		ret
AVISaveOptionsFree endp

AVISaveVA proc public a0:dword, a1:dword, a2:dword, a3:dword, a4:dword, a5:dword
		mov eax, 80044065h
		ret
AVISaveVA endp

AVISaveVW proc public a0:dword, a1:dword, a2:dword, a3:dword, a4:dword, a5:dword
		mov eax, 80044065h
		ret
AVISaveVW endp

AVIBuildFilterA proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIBuildFilterA endp

AVIBuildFilterW proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIBuildFilterW endp

AVIMakeFileFromStreams proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIMakeFileFromStreams endp

AVIStreamCreate proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
AVIStreamCreate endp

CreateEditableStream proc public a0:dword, a1:dword
		mov eax, 80044065h
		ret
CreateEditableStream endp

EditStreamCopy proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
EditStreamCopy endp

EditStreamCut proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
EditStreamCut endp

EditStreamPaste proc public a0:dword, a1:dword, a2:dword, a3:dword, a4:dword, a5:dword
		mov eax, 80044065h
		ret
EditStreamPaste endp

EditStreamClone proc public a0:dword, a1:dword
		mov eax, 80044065h
		ret
EditStreamClone endp

EditStreamSetNameA proc public a0:dword, a1:dword
		mov eax, 80044065h
		ret
EditStreamSetNameA endp

EditStreamSetInfoA proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
EditStreamSetInfoA endp

AVIClearClipboard proc public
		xor eax, eax
		ret
AVIClearClipboard endp

AVIGetFromClipboard proc public a0:dword
		mov eax, 80044065h
		ret
AVIGetFromClipboard endp

AVIPutFileOnClipboard proc public a0:dword
		mov eax, 80044065h
		ret
AVIPutFileOnClipboard endp

		end
