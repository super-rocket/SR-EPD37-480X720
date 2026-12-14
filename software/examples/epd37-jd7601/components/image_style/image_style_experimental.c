#include "image_style_experimental.h"
#include "image_style_lut.h"
#include <math.h>
#include <string.h>

// Kernels: https://tannerhelland.com/2012/12/28/dithering-eleven-algorithms-source-code.html
// Oklab matrices: Bjorn Ottosson, https://bottosson.github.io/posts/oklab/ (public domain).
static const float inks[6][3]={{0,0,0},{255,255,255},{255,255,0},
                             {255,0,0},{0,0,255},{0,255,0}};
static const uint8_t codes[6]={0,1,2,3,5,6};
static float clip(float v) { return v<0?0:v>255?255:v; }
static float max3(const float *v) { return fmaxf(v[0],fmaxf(v[1],v[2])); }
static float min3(const float *v) { return fminf(v[0],fminf(v[1],v[2])); }
static float gray(const float *v) { return .2126f*v[0]+.7152f*v[1]+.0722f*v[2]; }
static float linear_channel(float value) {
    value=clip(value); unsigned i=(unsigned)value;
    return i==255?1:srgb_linear[i]+(srgb_linear[i+1]-srgb_linear[i])*(value-i);
}
static float cube_root(float value) {
    // Exact near black, where uniform interpolation has a large relative error.
    if(value<1.0f/1024) return cbrtf(value);
    float position=fminf(value,1)*1024; unsigned i=(unsigned)position;
    return i==1024?1:cube_lut[i]+(cube_lut[i+1]-cube_lut[i])*(position-i);
}
static void oklab(const float p[3], float out[3]) {
    float r=linear_channel(p[0]), g=linear_channel(p[1]), b=linear_channel(p[2]);
    float l=cube_root(.4122214708f*r+.5363325363f*g+.0514459929f*b);
    float m=cube_root(.2119034982f*r+.6806995451f*g+.1073969566f*b);
    float s=cube_root(.0883024619f*r+.2817188376f*g+.6299787005f*b);
    out[0]=.2104542553f*l+.7936177850f*m-.0040720468f*s;
    out[1]=1.9779984951f*l-2.4285922050f*m+.4505937099f*s;
    out[2]=.0259040371f*l+.7827717662f*m-.8086757660f*s;
}
static void prepare(float p[3], image_style_t style) {
    float contrast=1.10f, saturation=1.38f;
    if(style==IMAGE_STYLE_PERCEPTUAL) { contrast=1.06f; saturation=1.25f; }
    if(style==IMAGE_STYLE_STUCKI) { contrast=1.06f; saturation=1.28f; }
    if(style==IMAGE_STYLE_ATKINSON) { contrast=1.14f; saturation=1.30f; }
    for(unsigned k=0;k<3;k++) p[k]=clip((p[k]-128)*contrast+128);
    float luminance=gray(p);
    // Keep strong colors instead of blending out-of-gamut cyan/magenta toward gray.
    for(unsigned k=0;k<3;k++) p[k]=clip(luminance+(p[k]-luminance)*saturation);
}
static void spread(float *row, int x, unsigned channel, float error, float weight) {
    row[(x+2)*3+channel]+=error*weight;
}
bool image_style_render_experimental(const image_style_source_t *source,unsigned w,unsigned h,
    image_style_t style,uint8_t *frame,void *workspace,image_style_yield_t yield,void *context) {
    size_t stride=(w+4)*3;
    memset(workspace,0,3*stride*sizeof(float)); memset(frame,0,(size_t)w*h/2);
    float *rows[3]={workspace,(float *)workspace+stride,(float *)workspace+2*stride};
    float perceptual_inks[6][3];
    if(style==IMAGE_STYLE_PERCEPTUAL) for(unsigned j=0;j<6;j++) oklab(inks[j],perceptual_inks[j]);
    for(unsigned y=0;y<h;y++) {
        const uint8_t *neighbors[3];
        if (!image_style_neighbors(source,w,h,y,neighbors)) return false;
        float *current=rows[y%3], *next=rows[(y+1)%3], *second=rows[(y+2)%3];
        int direction=(y&1)?-1:1;
        for(int x=direction==1?0:(int)w-1;x>=0 && x<(int)w;x+=direction) {
            size_t pixel=(size_t)y*w+x; float target[3], corrected[3], lab[3];
            for(unsigned k=0;k<3;k++) target[k]=neighbors[1][x*3+k];
            prepare(target,style);
            bool neutral=max3(target)-min3(target)<12;
            for(unsigned k=0;k<3;k++) corrected[k]=clip(target[k]+current[(x+2)*3+k]);
            if(neutral) corrected[0]=corrected[1]=corrected[2]=gray(corrected);
            if(style==IMAGE_STYLE_PERCEPTUAL) oklab(corrected,lab);
            unsigned best=0; float distance_min=1.0e30f;
            for(unsigned j=0;j<(neutral?2:6);j++) {
                float distance=0;
                for(unsigned k=0;k<3;k++) {
                    float d=style==IMAGE_STYLE_PERCEPTUAL?lab[k]-perceptual_inks[j][k]:corrected[k]-inks[j][k];
                    distance+=d*d;
                }
                if(distance<distance_min) { distance_min=distance; best=j; }
            }
            uint8_t code=codes[best];
            if(pixel&1) frame[pixel/2]|=code; else frame[pixel/2]|=(uint8_t)(code<<4);
            for(unsigned k=0;k<3;k++) {
                // RGB diffusion keeps the intended channel averages of ink mixtures.
                float error=corrected[k]-inks[best][k];
                if(style==IMAGE_STYLE_ATKINSON) {
                    spread(current,x+direction,k,error,1.0f/8); spread(current,x+2*direction,k,error,1.0f/8);
                    for(int dx=-1;dx<=1;dx++) spread(next,x+dx,k,error,1.0f/8);
                    spread(second,x,k,error,1.0f/8);
                } else if(style==IMAGE_STYLE_STUCKI) {
                    static const float a[5]={2,4,8,4,2}, b[5]={1,2,4,2,1};
                    spread(current,x+direction,k,error,8.0f/42); spread(current,x+2*direction,k,error,4.0f/42);
                    for(int dx=-2;dx<=2;dx++) { spread(next,x+dx,k,error,a[dx+2]/42); spread(second,x+dx,k,error,b[dx+2]/42); }
                } else {
                    spread(current,x+direction,k,error,7.0f/16); spread(next,x-direction,k,error,3.0f/16);
                    spread(next,x,k,error,5.0f/16); spread(next,x+direction,k,error,1.0f/16);
                }
            }
        }
        memset(current,0,stride*sizeof(float));
        if(yield && (y&15)==15) yield(context);
    }
    return true;
}
