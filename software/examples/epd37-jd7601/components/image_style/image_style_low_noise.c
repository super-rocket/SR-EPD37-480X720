#include "image_style_low_noise.h"
#include <string.h>

static const uint8_t codes[6] = {0, 1, 2, 3, 5, 6};
static const float palette[6][3] = {
    {0,0,0}, {255,255,255}, {255,255,0},
    {255,0,0}, {0,0,255}, {0,255,0}
};
static const uint8_t bayer4[16] = {
    0,8,2,10, 12,4,14,6, 3,11,1,9, 15,7,13,5
};

static float clip(float v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static float bound(float v, float limit) {
    return v < -limit ? -limit : v > limit ? limit : v;
}
static float distance(const float a[3], const float b[3]) {
    float d=0;
    for (unsigned k=0;k<3;k++) { float v=a[k]-b[k]; d+=v*v; }
    return d;
}
static unsigned nearest(const float p[3], float *out_distance) {
    unsigned best=0;
    float best_distance=distance(p,palette[0]);
    for (unsigned i=1;i<6;i++) {
        float d=distance(p,palette[i]);
        if (d<best_distance) { best_distance=d; best=i; }
    }
    if (out_distance) *out_distance=best_distance;
    return best;
}
static const uint8_t *sample(const uint8_t *const *rgb, unsigned w, unsigned h, int x, int y) {
    if (x<0) x=0; else if (x>=(int)w) x=(int)w-1;
    if (y<0) y=0; else if (y>=(int)h) y=(int)h-1;
    return rgb[y]+(size_t)x*3;
}
static void read_pixel(const uint8_t *p, float out[3]) {
    for (unsigned k=0;k<3;k++) out[k]=p[k];
}

/* Spatial weights 1/2/4; exclude neighbors whose RGB distance exceeds 64.
 * This smooths small noise while keeping high-contrast boundaries separate. */
static void edge_average(const uint8_t *const *rgb, unsigned w, unsigned h,
                         unsigned x, unsigned y, float out[3]) {
    const uint8_t *center=sample(rgb,w,h,(int)x,(int)y);
    unsigned total=0;
    float sum[3]={0};
    for (int dy=-1;dy<=1;dy++) for (int dx=-1;dx<=1;dx++) {
        const uint8_t *p=sample(rgb,w,h,(int)x+dx,(int)y+dy);
        unsigned difference=0;
        for (unsigned k=0;k<3;k++) { int d=(int)p[k]-center[k]; difference+=(unsigned)(d*d); }
        if (difference>64*64) continue;
        unsigned weight=(dx==0?2:1)*(dy==0?2:1);
        for (unsigned k=0;k<3;k++) sum[k]+=p[k]*weight;
        total+=weight;
    }
    for (unsigned k=0;k<3;k++) out[k]=sum[k]/total;
}

/* Lock quiet 3x3 neighborhoods: mean RGB-channel variance <= 100.
 * A uniform off-palette image always takes this branch, ignoring all errors. */
static bool quiet_region(const uint8_t *const *rgb, unsigned w, unsigned h,
                         unsigned x, unsigned y) {
    float sum[3]={0}, squares[3]={0}, variance=0;
    for (int dy=-1;dy<=1;dy++) for (int dx=-1;dx<=1;dx++) {
        const uint8_t *p=sample(rgb,w,h,(int)x+dx,(int)y+dy);
        for (unsigned k=0;k<3;k++) { sum[k]+=p[k]; squares[k]+=(float)p[k]*p[k]; }
    }
    for (unsigned k=0;k<3;k++) {
        float mean=sum[k]/9.0f;
        variance+=squares[k]/9.0f-mean*mean;
    }
    return variance<=300.0f;
}

static void median_pixel(const uint8_t *const *rgb, unsigned w, unsigned h,
                         unsigned x, unsigned y, float out[3]) {
    for (unsigned k=0;k<3;k++) {
        uint8_t values[9]; unsigned count=0;
        for (int dy=-1;dy<=1;dy++) for (int dx=-1;dx<=1;dx++)
            values[count++]=sample(rgb,w,h,(int)x+dx,(int)y+dy)[k];
        for (unsigned i=1;i<9;i++) {
            uint8_t v=values[i]; unsigned j=i;
            while (j && values[j-1]>v) { values[j]=values[j-1]; j--; }
            values[j]=v;
        }
        out[k]=values[4];
    }
}

static unsigned ordered_pixel(const float p[3], unsigned x, unsigned y) {
    float best_distance;
    unsigned closest=nearest(p,&best_distance);
    /* A 24-RGB-unit radius around an ink is a solid, noise-free lock. */
    if (best_distance<=24*24) return closest;
    unsigned first=closest, second=closest;
    float mix=0;
    /* Find the best clamped projection onto any of the 15 two-ink segments. */
    for (unsigned a=0;a<6;a++) for (unsigned b=a+1;b<6;b++) {
        float numerator=0, denominator=0, target[3];
        for (unsigned k=0;k<3;k++) {
            float delta=palette[b][k]-palette[a][k];
            numerator+=(p[k]-palette[a][k])*delta;
            denominator+=delta*delta;
        }
        float t=numerator/denominator;
        if (t<0) t=0; else if (t>1) t=1;
        for (unsigned k=0;k<3;k++) target[k]=palette[a][k]+t*(palette[b][k]-palette[a][k]);
        float d=distance(p,target);
        if (d<best_distance) { best_distance=d; first=a; second=b; mix=t; }
    }
    float threshold=(bayer4[(y&3)*4+(x&3)]+0.5f)/16.0f;
    return mix>threshold?second:first;
}

/* Only local, low-contrast neighbors receive an error. Keep each accumulator
 * within +/-24 RGB units; errors themselves are capped before weak diffusion. */
static void diffuse(const uint8_t *const *rgb, unsigned w, unsigned h, int x, int y,
                    int next_x, int next_y, float *row, const float error[3], float weight) {
    if (next_x<0 || next_x>=(int)w || next_y<0 || next_y>=(int)h) return;
    const uint8_t *a=sample(rgb,w,h,x,y), *b=sample(rgb,w,h,next_x,next_y);
    unsigned difference=0;
    for (unsigned k=0;k<3;k++) { int d=(int)a[k]-b[k]; difference+=(unsigned)(d*d); }
    if (difference>64*64) return;
    for (unsigned k=0;k<3;k++) {
        size_t index=((size_t)next_x+1)*3+k;
        row[index]=bound(row[index]+error[k]*weight,24.0f);
    }
}

bool image_style_render_low_noise(const image_style_source_t *source, unsigned w, unsigned h,
    image_style_t style, uint8_t *frame, void *workspace,
    image_style_yield_t yield, void *context) {
    if (style<IMAGE_STYLE_CLEAN || style>IMAGE_STYLE_SOLID) return false;
    size_t row_values=((size_t)w+2)*3;
    float *current=workspace, *following=current+row_values;
    memset(workspace,0,row_values*2*sizeof(float));
    memset(frame,0,(size_t)w*h/2);
    for (unsigned y=0;y<h;y++) {
        const uint8_t *neighbors[3];
        if (!image_style_neighbors(source,w,h,y,neighbors)) return false;
        memset(following,0,row_values*sizeof(float));
        int direction=(y&1)?-1:1;
        for (int x=direction==1?0:(int)w-1;x>=0 && x<(int)w;x+=direction) {
            float target[3];
            read_pixel(sample(neighbors,w,3,x,1),target);
            bool spread=style==IMAGE_STYLE_SMOOTH || style==IMAGE_STYLE_EDGECLEAN;
            if (style==IMAGE_STYLE_SMOOTH) edge_average(neighbors,w,3,(unsigned)x,1,target);
            else if (style==IMAGE_STYLE_SOLID) median_pixel(neighbors,w,3,(unsigned)x,1,target);
            else if (style==IMAGE_STYLE_EDGECLEAN && quiet_region(neighbors,w,3,(unsigned)x,1)) spread=false;
            unsigned best;
            if (style==IMAGE_STYLE_ORDERED) best=ordered_pixel(target,(unsigned)x,y);
            else {
                float corrected[3];
                for (unsigned k=0;k<3;k++) corrected[k]=clip(target[k]+(spread?current[((size_t)x+1)*3+k]:0));
                best=nearest(corrected,NULL);
                if (spread) {
                    float error[3];
                    float strength=style==IMAGE_STYLE_SMOOTH?0.30f:0.25f;
                    for (unsigned k=0;k<3;k++) error[k]=bound(corrected[k]-palette[best][k],48.0f)*strength;
                    diffuse(neighbors,w,3,x,1,x+direction,1,current,error,7.0f/16);
                    diffuse(neighbors,w,3,x,1,x-direction,2,following,error,3.0f/16);
                    diffuse(neighbors,w,3,x,1,x,2,following,error,5.0f/16);
                    diffuse(neighbors,w,3,x,1,x+direction,2,following,error,1.0f/16);
                }
            }
            size_t pixel=(size_t)y*w+(unsigned)x;
            if (pixel&1) frame[pixel/2]|=codes[best];
            else frame[pixel/2]|=(uint8_t)(codes[best]<<4);
        }
        float *swap=current; current=following; following=swap;
        if (yield && (y&15)==15) yield(context);
    }
    return true;
}
