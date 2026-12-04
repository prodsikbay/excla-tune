// Offline test harness: runs the EXCLA 2A engine over a raw float32 file.
// usage: twoa_render in.f32 out.f32 sampleRate channels [key=value ...]
//   gain=40 pr=46 limit=0|1 hf=50 analog=0|50|60 mix=100 trim=0 block=256 gr=path.csv
#include "../TwoA/Source/dsp/OptoEngine.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace excla::twoa;

int main (int argc, char** argv)
{
    if (argc < 5) { std::fprintf (stderr, "usage: twoa_render in.f32 out.f32 sr ch [k=v...]\n"); return 1; }
    const double sr = std::atof (argv[3]);
    const int ch = std::atoi (argv[4]);
    Settings s;
    std::string grPath;
    int block = 256;
    for (int i = 5; i < argc; ++i)
    {
        const std::string a = argv[i];
        const auto eq = a.find ('=');
        if (eq == std::string::npos) continue;
        const std::string k = a.substr (0, eq), v = a.substr (eq + 1);
        const float f = (float) std::atof (v.c_str());
        if (k == "gain") s.gain = f;
        else if (k == "pr") s.peakReduction = f;
        else if (k == "limit") s.limit = f > 0.5f;
        else if (k == "hf") s.hiFreq = f;
        else if (k == "analog") s.analog = f > 55.0f ? 2 : f > 1.0f ? 1 : 0;
        else if (k == "mix") s.mix = f / 100.0f;
        else if (k == "trim") s.trimDb = f;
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
    eng.setSettings (s);

    FILE* fg = grPath.empty() ? nullptr : std::fopen (grPath.c_str(), "w");
    if (fg) std::fprintf (fg, "time,gr\n");
    for (size_t pos = 0; pos < frames; pos += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, frames - pos);
        float* ptrs[2] = { data[0].data() + pos, ch > 1 ? data[1].data() + pos : nullptr };
        eng.process (ptrs, n);
        if (fg) std::fprintf (fg, "%.5f,%.4f\n", (double) (pos + (size_t) n) / sr, eng.currentGainReduction());
    }
    if (fg) std::fclose (fg);

    for (size_t i = 0; i < frames; ++i)
        for (int c = 0; c < ch; ++c) inter[i * (size_t) ch + (size_t) c] = data[(size_t) c][i];
    FILE* fo = std::fopen (argv[2], "wb");
    std::fwrite (inter.data(), sizeof (float), inter.size(), fo);
    std::fclose (fo);
    return 0;
}
