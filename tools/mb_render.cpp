// Offline test harness: runs the EXCLA MB engine over a raw float32 file.
// usage: mb_render in.f32 out.f32 sampleRate channels [key=value ...]
//   global: mode=multi|wide detect=rms|peak knee=0.5 out=0 mix=100 block=256 gr=path.csv
//   per band (1-6): b3_freq=1000 b3_q=1 b3_thresh=-20 b3_gain=0 b3_range=-8 b3_attack=16 b3_release=25 b3_on=1 b3_solo=0 b3_byp=0
#include "../MB/Source/dsp/MultibandEngine.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace excla::mb;

int main (int argc, char** argv)
{
    if (argc < 5) { std::fprintf (stderr, "usage: mb_render in.f32 out.f32 sr ch [k=v...]\n"); return 1; }
    const double sr = std::atof (argv[3]);
    const int ch = std::atoi (argv[4]);
    Settings s;
    const float fr[] = { 92, 250, 1000, 2500, 5000, 11000 }, at[] = { 16, 34.9f, 16, 5, 2, 16 }, rl[] = { 160, 40.3f, 25, 10, 5, 160 };
    for (int b = 0; b < kBands; ++b) { s.band[(size_t) b].freq = fr[b]; s.band[(size_t) b].attackMs = at[b]; s.band[(size_t) b].releaseMs = rl[b]; }
    std::string grPath;
    int block = 256;
    for (int i = 5; i < argc; ++i)
    {
        const std::string a = argv[i];
        const auto eq = a.find ('=');
        if (eq == std::string::npos) continue;
        const std::string k = a.substr (0, eq), v = a.substr (eq + 1);
        const float f = (float) std::atof (v.c_str());
        if (k.size() > 3 && k[0] == 'b' && k[2] == '_')
        {
            const int b = k[1] - '1';
            if (b < 0 || b >= kBands) continue;
            auto& p = s.band[(size_t) b];
            const std::string n = k.substr (3);
            if (n == "freq") p.freq = f; else if (n == "q") p.q = f; else if (n == "thresh") p.threshDb = f;
            else if (n == "gain") p.gainDb = f; else if (n == "range") p.rangeDb = f; else if (n == "attack") p.attackMs = f;
            else if (n == "release") p.releaseMs = f; else if (n == "on") p.on = f > 0.5f; else if (n == "solo") p.solo = f > 0.5f;
            else if (n == "byp") p.bypass = f > 0.5f;
        }
        else if (k == "mode") s.wideband = v == "wide";
        else if (k == "detect") s.peak = v == "peak";
        else if (k == "knee") s.knee = f;
        else if (k == "out") s.outputDb = f;
        else if (k == "mix") s.mix = f / 100.0f;
        else if (k == "block") block = (int) f;
        else if (k == "gr") grPath = v;
    }

    FILE* fi = std::fopen (argv[1], "rb");
    if (! fi) return 2;
    std::fseek (fi, 0, SEEK_END);
    const long bytes = std::ftell (fi);
    std::fseek (fi, 0, SEEK_SET);
    const size_t frames = (size_t) bytes / sizeof (float) / (size_t) ch;
    std::vector<float> inter (frames * (size_t) ch);
    if (std::fread (inter.data(), sizeof (float), inter.size(), fi) != inter.size()) return 3;
    std::fclose (fi);

    std::vector<std::vector<float>> data ((size_t) ch, std::vector<float> (frames));
    for (size_t i = 0; i < frames; ++i)
        for (int c = 0; c < ch; ++c) data[(size_t) c][i] = inter[i * (size_t) ch + (size_t) c];

    Engine eng;
    eng.setSettings (s);
    eng.prepare (sr, ch);

    FILE* fg = grPath.empty() ? nullptr : std::fopen (grPath.c_str(), "w");
    if (fg) std::fprintf (fg, "time,b1,b2,b3,b4,b5,b6\n");
    for (size_t pos = 0; pos < frames; pos += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, frames - pos);
        float* ptrs[2] = { data[0].data() + pos, ch > 1 ? data[1].data() + pos : nullptr };
        eng.process (ptrs, n);
        if (fg)
        {
            std::fprintf (fg, "%.5f", (double) (pos + (size_t) n) / sr);
            for (int b = 0; b < kBands; ++b) std::fprintf (fg, ",%.4f", eng.gainChangeDb (b));
            std::fprintf (fg, "\n");
        }
    }
    if (fg) std::fclose (fg);

    for (size_t i = 0; i < frames; ++i)
        for (int c = 0; c < ch; ++c) inter[i * (size_t) ch + (size_t) c] = data[(size_t) c][i];
    FILE* fo = std::fopen (argv[2], "wb");
    std::fwrite (inter.data(), sizeof (float), inter.size(), fo);
    std::fclose (fo);
    return 0;
}
