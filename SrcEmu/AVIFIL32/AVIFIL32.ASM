;--- AVIFIL32.DLL: the AVI file functions of Video for Windows, without AVI support: opening a file
;--- fails (AVIERR_FILEOPEN), the other calls answer AVIERR_UNSUPPORTED. HX has no AVIFIL32.DLL, and
;--- programs that only import it (to record a video on request: MADNESS by Orion, Takeover 99;
;--- AVIFileExit at the end: Orion's "Purple") did not even start.

		.386
		.MODEL FLAT, stdcall
		option casemap:none
		option proc:private

		.CODE

AVIFileInit proc public
		ret
AVIFileInit endp

AVIFileExit proc public
		ret
AVIFileExit endp

AVIFileOpenA proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044067h
		ret
AVIFileOpenA endp

AVIFileOpenW proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044067h
		ret
AVIFileOpenW endp

AVIFileAddRef proc public a0:dword
		xor eax, eax
		ret
AVIFileAddRef endp

AVIFileRelease proc public a0:dword
		xor eax, eax
		ret
AVIFileRelease endp

AVIFileInfoA proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIFileInfoA endp

AVIFileInfoW proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIFileInfoW endp

AVIFileInfo proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIFileInfo endp

AVIFileGetStream proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
AVIFileGetStream endp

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

AVIStreamAddRef proc public a0:dword
		xor eax, eax
		ret
AVIStreamAddRef endp

AVIStreamRelease proc public a0:dword
		xor eax, eax
		ret
AVIStreamRelease endp

AVIStreamInfoA proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIStreamInfoA endp

AVIStreamInfoW proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIStreamInfoW endp

AVIStreamInfo proc public a0:dword, a1:dword, a2:dword
		mov eax, 80044065h
		ret
AVIStreamInfo endp

AVIStreamReadFormat proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
AVIStreamReadFormat endp

AVIStreamSetFormat proc public a0:dword, a1:dword, a2:dword, a3:dword
		mov eax, 80044065h
		ret
AVIStreamSetFormat endp

AVIStreamRead proc public a0:dword, a1:dword, a2:dword, a3:dword, a4:dword, a5:dword, a6:dword
		mov eax, 80044065h
		ret
AVIStreamRead endp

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

AVIStreamStart proc public a0:dword
		xor eax, eax
		ret
AVIStreamStart endp

AVIStreamLength proc public a0:dword
		xor eax, eax
		ret
AVIStreamLength endp

AVIStreamFindSample proc public a0:dword, a1:dword, a2:dword
		mov eax, -1
		ret
AVIStreamFindSample endp

AVIStreamSampleToTime proc public a0:dword, a1:dword
		mov eax, -1
		ret
AVIStreamSampleToTime endp

AVIStreamTimeToSample proc public a0:dword, a1:dword
		mov eax, -1
		ret
AVIStreamTimeToSample endp

AVIStreamOpenFromFileA proc public a0:dword, a1:dword, a2:dword, a3:dword, a4:dword, a5:dword
		mov eax, 80044067h
		ret
AVIStreamOpenFromFileA endp

AVIStreamOpenFromFileW proc public a0:dword, a1:dword, a2:dword, a3:dword, a4:dword, a5:dword
		mov eax, 80044067h
		ret
AVIStreamOpenFromFileW endp

AVIStreamOpenFromFile proc public a0:dword, a1:dword, a2:dword, a3:dword, a4:dword, a5:dword
		mov eax, 80044067h
		ret
AVIStreamOpenFromFile endp

AVIStreamGetFrameOpen proc public a0:dword, a1:dword
		xor eax, eax
		ret
AVIStreamGetFrameOpen endp

AVIStreamGetFrame proc public a0:dword, a1:dword
		xor eax, eax
		ret
AVIStreamGetFrame endp

AVIStreamGetFrameClose proc public a0:dword
		xor eax, eax
		ret
AVIStreamGetFrameClose endp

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
