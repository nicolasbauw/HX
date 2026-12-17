
externdef g_hwo:dword
externdef g_hwoFlags:dword

HWOF_PAUSED equ 1

DSOBJ   struct
vft			dd ?
dwCnt		dd ?
hwnd		dd ?
dwFlags		dd ?
dwCoopFlags	dd ?
pBuffers	dd ?
DSOBJ   ends

Create@DirectSoundBuffer proto :ptr, :ptr DSBUFFERDESC, :ptr dword, :ptr

