#include "../effects/common/frost_dsp.c"
#include "../effects/common/amp_clip.h"
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif
API float dp_germanium(float x,float p){float z[1]={p};return frost_germanium_clip_aa(z,x);}
API void dp_biased_pair(float *x,float bias)
{float b2=bias*bias;frost_amp_clip2b(x,x+1,bias,27.0f+9.0f*b2,bias*(27.0f+b2));}
