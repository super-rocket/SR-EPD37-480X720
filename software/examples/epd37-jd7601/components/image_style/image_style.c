#include "image_style.h"
#include "image_style_experimental.h"
#include "image_style_low_noise.h"
#include <string.h>

static const uint8_t codes[6] = {0, 1, 2, 3, 5, 6};
static const float palette[6][3] = {
    {0,0,0}, {255,255,255}, {255,255,0},
    {255,0,0}, {0,0,255}, {0,255,0}
};
static const char *names[IMAGE_STYLE_COUNT] = {
    "Natural", "Vivid", "Soft", "Poster", "Mono", "Retro",
    "Rich", "Perceptual", "Stucki", "Atkinson",
    "Clean", "Smooth", "EdgeClean", "Ordered", "Solid"
};
static float clip(float value) { return value < 0 ? 0 : value > 255 ? 255 : value; }
static float largest(const float p[3]) {
    float v=p[0]>p[1]?p[0]:p[1]; return v>p[2]?v:p[2];
}
static float smallest(const float p[3]) {
    float v=p[0]<p[1]?p[0]:p[1]; return v<p[2]?v:p[2];
}
static float luma(const float p[3]) { return .2126f*p[0]+.7152f*p[1]+.0722f*p[2]; }

const char *image_style_name(image_style_t style) {
    return (unsigned)style < IMAGE_STYLE_COUNT ? names[style] : "Invalid";
}
size_t image_style_workspace_bytes(unsigned width) {
    return width >= 2 && width <= 4096 ? 3*(width+4)*3*sizeof(float) : 0;
}

static void transform(float p[3], image_style_t style) {
    float gray=luma(p);
    if (style==IMAGE_STYLE_MONO) {
        p[0]=p[1]=p[2]=gray;
    } else if (style==IMAGE_STYLE_RETRO) {
        p[0]=clip(gray*1.02f+18);
        p[1]=clip(gray*.83f+18);
        p[2]=clip(gray*.60f+12);
    } else if (style==IMAGE_STYLE_VIVID || style==IMAGE_STYLE_SOFT) {
        float contrast=style==IMAGE_STYLE_VIVID?1.12f:.88f;
        float saturation=style==IMAGE_STYLE_VIVID?1.20f:.78f;
        float lift=style==IMAGE_STYLE_VIVID?0:6;
        for (unsigned k=0;k<3;k++) p[k]=clip((p[k]-128)*contrast+128+lift);
        gray=luma(p);
        for (unsigned k=0;k<3;k++) p[k]=clip(gray+(p[k]-gray)*saturation);
    }
}

static void fit_gamut(float p[3]) {
    float difference=p[0]-p[1];
    if (difference<0) difference=-difference;
    float extent=p[2]+difference;
    if (extent>255) {
        float gray=(largest(p)+smallest(p))*.5f;
        float scale=.90f*(255-gray)/(extent-gray);
        for (unsigned k=0;k<3;k++) p[k]=gray+(p[k]-gray)*scale;
    }
    // Match the 8-bit targets used by the existing desktop converter.
    for (unsigned k=0;k<3;k++) p[k]=(float)(unsigned)(clip(p[k])+.5f);
}

static uint8_t poster_pixel(const uint8_t *rows[3], unsigned w,
                            unsigned x) {
    // A small spatial average suppresses isolated noise before six-color flattening.
    float p[3]={0};
    for (int dy=-1;dy<=1;dy++) {
        const uint8_t *row = rows[dy+1];
        for (int dx=-1;dx<=1;dx++) {
            int xx=(int)x+dx; if(xx<0) xx=0; if(xx>=(int)w) xx=(int)w-1;
            size_t i=(size_t)xx*3;
            for(unsigned k=0;k<3;k++) p[k]+=row[i+k]/9.0f;
        }
    }
    float hi=largest(p), lo=smallest(p), chroma=hi-lo, gray=luma(p);
    if(gray<45) return 0;
    if(chroma<40 || chroma/hi<.18f) return gray>=145?1:0;
    float hue;
    if(hi==p[0]) hue=60*(p[1]-p[2])/chroma;
    else if(hi==p[1]) hue=120+60*(p[2]-p[0])/chroma;
    else hue=240+60*(p[0]-p[1])/chroma;
    if(hue<0) hue+=360;
    if(hue<35 || hue>=290) return 3;
    if(hue<85) return 2;
    if(hue<170) return 6;
    return 5;
}

bool image_style_render(const uint8_t *rgb, size_t rgb_len, unsigned w,
                        unsigned h, image_style_t style,
                        uint8_t *frame, size_t frame_len,
                        void *workspace, size_t workspace_len,
                        image_style_yield_t yield, void *context) {
    if (!rgb || rgb_len < (size_t)w*h*3 || w > 4096 || h > 4096) return false;
    image_style_source_t source = {.pixels = rgb};
    return image_style_render_rows(&source, w, h, style, frame, frame_len, workspace, workspace_len, yield, context);
}
bool image_style_render_rows(const image_style_source_t *source, unsigned w, unsigned h,
                             image_style_t style, uint8_t *frame, size_t frame_len,
                             void *workspace, size_t workspace_len, image_style_yield_t yield, void *context) {
    size_t needed=image_style_workspace_bytes(w);
    if(!source || (!source->pixels && !source->row) || !frame || !workspace || !needed || !h || h>4096 || (w&1) ||
       (unsigned)style>=IMAGE_STYLE_COUNT || workspace_len<needed ||
       frame_len<(size_t)w*h/2) return false;
    if(style>=IMAGE_STYLE_CLEAN)
        return image_style_render_low_noise(source,w,h,style,frame,workspace,yield,context);
    if(style>=IMAGE_STYLE_RICH)
        return image_style_render_experimental(source,w,h,style,frame,workspace,yield,context);
    memset(frame,0,(size_t)w*h/2);
    memset(workspace,0,needed);
    float *current=workspace, *following=current+(w+2)*3;
    for(unsigned y=0;y<h;y++) {
        const uint8_t *neighbors[3];
        if (!image_style_neighbors(source,w,h,y,neighbors)) return false;
        memset(following,0,(w+2)*3*sizeof(float));
        int direction=(y&1)?-1:1;
        for(int x=(direction==1?0:(int)w-1); x>=0 && x<(int)w; x+=direction) {
            size_t pixel=(size_t)y*w+x;
            uint8_t code;
            if(style==IMAGE_STYLE_POSTER) {
                code=poster_pixel(neighbors,w,(unsigned)x);
            } else {
                float target[3], corrected[3];
                for(unsigned k=0;k<3;k++) target[k]=neighbors[1][x*3+k];
                transform(target,style);
                fit_gamut(target);
                for(unsigned k=0;k<3;k++) corrected[k]=clip(target[k]+current[(x+1)*3+k]);
                bool neutral=style==IMAGE_STYLE_MONO || largest(target)-smallest(target)<40;
                if(neutral) corrected[0]=corrected[1]=corrected[2]=luma(corrected);
                unsigned best=0;
                float best_distance=1.0e30f;
                for(unsigned j=0;j<(neutral?2:6);j++) {
                    float distance=0;
                    for(unsigned k=0;k<3;k++) {
                        float d=corrected[k]-palette[j][k]; distance+=d*d;
                    }
                    if(distance<best_distance) { best_distance=distance; best=j; }
                }
                code=codes[best];
                for(unsigned k=0;k<3;k++) {
                    float error=corrected[k]-palette[best][k];
                    current[(x+1+direction)*3+k]+=error*(7.0f/16);
                    following[(x+1-direction)*3+k]+=error*(3.0f/16);
                    following[(x+1)*3+k]+=error*(5.0f/16);
                    following[(x+1+direction)*3+k]+=error*(1.0f/16);
                }
            }
            if(pixel&1) frame[pixel/2]|=code;
            else frame[pixel/2]|=(uint8_t)(code<<4);
        }
        float *swap=current; current=following; following=swap;
        if(yield && (y&15)==15) yield(context);
    }
    return true;
}
