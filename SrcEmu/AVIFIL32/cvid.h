/* Cinepak (cvid) decoder, written from the format's public description (the layout FFmpeg's cinepak.c also follows). */
typedef struct cvid_ctx cvid_ctx;
cvid_ctx *cvid_open(int width, int height);
void cvid_close(cvid_ctx *c);
/* decodes one frame; the result is the top-down BGR picture (stride in *stride), NULL on error */
const unsigned char *cvid_decode(cvid_ctx *c, const unsigned char *data, unsigned size, int *stride);
/* the picture last decoded */
const unsigned char *cvid_picture(cvid_ctx *c, int *stride);
