// Filtering gamma-encoded data: a black and white checkerboard must average to one half in linear light.
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>
#include "Ptexture.h"
using namespace Ptex;

static int failures = 0;
static void check(const char* what, float got, float expected)
{
    if (std::fabs(got - expected) > 0.01f) {
        printf("FAIL %s: got %f, expected %f\n", what, got, expected);
        failures++;
    }
}

int main()
{
    const float gamma = 2.2f;
    const char* path = "gammatest.ptx";
    String error;
    // one face, 64 x 64, checkerboard of single texels; channel 1 is a constant mid grey
    {
        PtexWriter* w = PtexWriter::open(path, mt_quad, dt_uint8, 2, -1, 1, error);
        if (!w) { printf("%s\n", error.c_str()); return 1; }
        std::vector<uint8_t> data(64 * 64 * 2);
        for (int v = 0; v < 64; v++)
            for (int u = 0; u < 64; u++) {
                data[2 * (v * 64 + u)] = (u + v) % 2 ? 255 : 0;
                data[2 * (v * 64 + u) + 1] = 128;
            }
        int adj[4] = {-1, -1, -1, -1};
        w->writeFace(0, FaceInfo(Res(6, 6), adj, adj), data.data());
        if (!w->close(error)) { printf("%s\n", error.c_str()); return 1; }
        w->release();
    }
    PtexTexture* tx = PtexTexture::open(path, error);
    if (!tx) { printf("%s\n", error.c_str()); return 1; }

    const float grey = std::pow(128 / 255.0f, gamma);
    PtexFilter::FilterType types[] = {PtexFilter::f_box, PtexFilter::f_bilinear, PtexFilter::f_gaussian,
                                      PtexFilter::f_bspline};
    // footprints from a few texels (full resolution) to the whole face (smallest reductions)
    float widths[] = {1 / 64.f, 1 / 16.f, 1 / 4.f, 1.f};
    for (auto type : types)
        for (float width : widths) {
            float r[2];
            PtexFilter::Options linear(type, false, 0, false, gamma);
            PtexFilter::eval(tx, linear, r, 0, 2, 0, 0.5f, 0.5f, width, 0, 0, width);
            // narrow bilinear lookups at a texel corner also average the checkerboard to one half
            check("linear checkerboard", r[0], 0.5f);
            check("linear grey", r[1], grey);
            PtexFilter::Options plain(type);
            PtexFilter::eval(tx, plain, r, 0, 2, 0, 0.5f, 0.5f, width, 0, 0, width);
            check("encoded checkerboard", r[0], 0.5f);
            check("encoded grey", r[1], 128 / 255.0f);
        }

    // the 1x1 reduction is the encoding of the linear average
    {
        PtexPtr<PtexFaceData> one(tx->getDataLinearReduced(0, Res(0, 0), gamma));
        check("1x1 reduction", static_cast<uint8_t*>(one->getData())[0] / 255.0f, std::pow(0.5f, 1 / gamma));
    }

    // point filtering decodes the single texel
    float r[2];
    PtexFilter::eval(tx, PtexFilter::Options(PtexFilter::f_point, false, 0, false, gamma), r, 0, 2, 0,
                     0.5f / 64, 0.5f / 64, 0, 0, 0, 0);
    check("point black", r[0], 0.0f);
    check("point grey", r[1], grey);

    tx->release();
    if (!failures) printf("gammatest passed\n");
    return failures != 0;
}
