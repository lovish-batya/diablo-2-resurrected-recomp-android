#include "sharpen.hpp"

#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

using prototype::Pixel;
using prototype::sharpen;

static int checks = 0;
static void check(bool ok, const char* message) {
    ++checks;
    if (!ok) throw std::runtime_error(message);
}
static bool near(float a, float b, float eps = 1e-6f) {
    return std::abs(a - b) <= eps;
}
static bool same(float a, float b) {
    return std::memcmp(&a, &b, sizeof a) == 0;
}
static bool same_pixel(const Pixel& a, const Pixel& b) {
    return same(a.r,b.r) && same(a.g,b.g) && same(a.b,b.b) && same(a.a,b.a);
}
static Pixel gray(float v, float a = 1.0f) { return {v,v,v,a}; }

// Synthetic opaque background and straight-alpha UI, used only in this test.
static Pixel overlay(Pixel scene, Pixel ui) {
    return {ui.r * ui.a + scene.r * (1-ui.a),
            ui.g * ui.a + scene.g * (1-ui.a),
            ui.b * ui.a + scene.b * (1-ui.a), 1.0f};
}

int main() {
    try {
        const std::vector<Pixel> edge = {gray(0),gray(.25f),gray(.75f),gray(1)};
        auto out = sharpen(edge, 4, 1, 1.0f);
        check(near(out[1].r,.1875f) && near(out[2].r,.8125f), "soft edge response");
        check(same_pixel(out[0],edge[0]) && same_pixel(out[3],edge[3]), "edge clamping");
        auto half = sharpen(edge, 4, 1, .5f);
        check(near(half[1].r,.21875f) && near(half[2].r,.78125f), "strength scaling");
        std::cout << "soft-edge: 0.25/0.75 -> " << out[1].r << "/" << out[2].r << "\n";

        const std::vector<Pixel> hidden = {{-0.0f,.3f,.6f,0},gray(.3f,.5f)};
        auto bypass = sharpen(hidden, 2, 1, 0.0f);
        check(same_pixel(bypass[0],hidden[0]) && same_pixel(bypass[1],hidden[1]), "zero bitwise bypass");
        check(same_pixel(sharpen({gray(.4f,.3f)},1,1,1)[0],gray(.4f,.3f)), "single pixel");
        const std::vector<Pixel> flat(15, Pixel{.2f,.5f,.8f,.4f});
        for (const Pixel& p : sharpen(flat,5,3,1))
            check(same_pixel(p,flat[0]), "flat field and image boundary unchanged");

        // Different hidden colors at alpha zero cannot influence visible neighbors.
        const std::vector<Pixel> a = {{1,0,1,0},gray(.4f,.5f),gray(.7f,.5f)};
        const std::vector<Pixel> b = {{0,1,0,0},gray(.4f,.5f),gray(.7f,.5f)};
        auto oa = sharpen(a,3,1,1), ob = sharpen(b,3,1,1);
        check(same_pixel(oa[0],a[0]) && same_pixel(ob[0],b[0]), "preserve hidden RGB");
        check(same_pixel(oa[1],ob[1]) && same_pixel(oa[2],ob[2]), "transparent neighbor isolation");
        check(same(oa[1].a,a[1].a) && same(oa[2].a,a[2].a), "partial alpha unchanged");

        // UI is composited after sharpening; it is never passed to the filter.
        const std::vector<Pixel> ui = {{.8f,.2f,.1f,0}, {.9f,.1f,.2f,1},
                                       {.3f,.7f,.2f,.5f}, {.2f,.3f,.8f,1}};
        const auto ui_before = ui;
        for (std::size_t i=0;i<ui.size();++i) {
            Pixel before = overlay(edge[i],ui[i]), after = overlay(out[i],ui[i]);
            check(same_pixel(ui[i],ui_before[i]), "UI input unchanged");
            if (ui[i].a == 1) check(same_pixel(before,after), "opaque UI output unchanged");
            check(near(after.r-before.r,(1-ui[i].a)*(out[i].r-edge[i].r)),
                  "translucent UI only transmits scene change");
        }

        // Deterministic property tests include narrow and one-pixel dimensions.
        std::mt19937 rng(83712);
        std::uniform_real_distribution<float> d(0.0f,1.0f);
        std::size_t pixels = 0;
        for (std::size_t h=1;h<=9;++h) for (std::size_t w=1;w<=9;++w)
            for (int trial=0;trial<20;++trial) {
                std::vector<Pixel> image(w*h);
                for (auto& p:image) p={d(rng),d(rng),d(rng),d(rng)};
                auto result=sharpen(image,w,h,d(rng));
                auto zero=sharpen(image,w,h,0.0f);
                for (std::size_t y=0;y<h;++y) for (std::size_t x=0;x<w;++x) {
                    const std::size_t i=y*w+x;
                    const Pixel& p=image[i]; const Pixel& q=result[i];
                    check(same_pixel(p,zero[i]),"randomized zero bitwise bypass");
                    check(same(p.a,q.a),"alpha bit preservation");
                    check(prototype::normalized(q.r) && prototype::normalized(q.g) &&
                          prototype::normalized(q.b),"normalized output");
                    const Pixel* ns[4]={&image[y*w+(x?x-1:x)],
                        &image[y*w+(x+1<w?x+1:x)],
                        &image[(y?y-1:y)*w+x], &image[(y+1<h?y+1:y)*w+x]};
                    const float pc[3]={p.r,p.g,p.b}, qc[3]={q.r,q.g,q.b};
                    for(int k=0;k<3;++k) {
                        float lo=pc[k],hi=pc[k];
                        for(const Pixel* v:ns) if(v->a>0) {
                            float z=k==0?v->r:k==1?v->g:v->b;
                            lo=std::min(lo,z); hi=std::max(hi,z);
                        }
                        check(qc[k]>=lo && qc[k]<=hi,"local extrema");
                    }
                    ++pixels;
                }
            }
        bool bad=false;
        try { (void)sharpen(edge,4,1,std::numeric_limits<float>::quiet_NaN()); }
        catch(const std::invalid_argument&) { bad=true; }
        check(bad,"reject invalid strength");
        bad=false;
        try { (void)sharpen(edge,3,1,1); }
        catch(const std::invalid_argument&) { bad=true; }
        check(bad,"reject invalid dimensions");
        bad=false;
        try { (void)sharpen({},std::numeric_limits<std::size_t>::max(),2,1); }
        catch(const std::invalid_argument&) { bad=true; }
        check(bad,"reject dimension overflow");
        bad=false;
        try { (void)sharpen({{2,0,0,1}},1,1,1); }
        catch(const std::invalid_argument&) { bad=true; }
        check(bad,"reject non-normalized input");
        std::cout << "PASS: " << checks << " checks, " << pixels
                  << " randomized synthetic pixels\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n";
        return 1;
    }
}
