// Offline test harness: runs the EXCLA TUNE engine over a raw float32 file.
// usage: render in.f32 out.f32 sampleRate channels [key=value ...]
//   speed=15 nt=120 tolc=0 tolt=0 corr=100 vib=0 vibdepth=100 formant=1 formamt=100
//   ref=440 min=60 max=1100 scale=chromatic|major|minor root=0 midi=-1 block=256 meters=path.csv
#include "../Source/dsp/TuneEngine.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace excla;

int main (int argc, char** argv)
{
    if (argc < 5) { std::fprintf (stderr, "usage: render in.f32 out.f32 sr ch [k=v...]\n"); return 1; }
    const double sr = std::atof (argv[3]);
    const int ch = std::atoi (argv[4]);
    TuneSettings s;
    std::string scale = "chromatic", metersPath;
    int root = 0, block = 256;
    for (int i = 5; i < argc; ++i)
    {
        std::string a = argv[i];
        auto eq = a.find ('=');
        if (eq == std::string::npos) continue;
        std::string k = a.substr (0, eq), v = a.substr (eq + 1);
        const float f = (float) std::atof (v.c_str());
        if (k == "speed") s.speedMs = f;
        else if (k == "nt") s.noteTransitionMs = f;
        else if (k == "tolc") s.toleranceCents = f;
        else if (k == "tolt") s.toleranceTimeMs = f;
        else if (k == "corr") s.correction = f / 100.0f;
        else if (k == "vib") s.vibratoOn = f > 0.5f;
        else if (k == "vibdepth") s.vibratoDepth = f / 100.0f;
        else if (k == "formant") s.formantOn = f > 0.5f;
        else if (k == "formamt") s.formantAmount = f / 100.0f;
        else if (k == "ref") s.referenceHz = f;
        else if (k == "min") s.minHz = f;
        else if (k == "max") s.maxHz = f;
        else if (k == "midi") s.midiTargetNote = (int) f;
        else if (k == "scale") scale = v;
        else if (k == "root") root = (int) f;
        else if (k == "block") block = (int) f;
        else if (k == "meters") metersPath = v;
    }
    static const int major[7] = { 0, 2, 4, 5, 7, 9, 11 }, minor[7] = { 0, 2, 3, 5, 7, 8, 10 };
    for (int n = 0; n < 128; ++n)
    {
        if (scale == "chromatic") { s.notes[(size_t) n] = NoteStatus::Legal; continue; }
        const int pc = ((n - root) % 12 + 12) % 12;
        const int* sc = scale == "major" ? major : minor;
        bool in = false;
        for (int j = 0; j < 7; ++j) in |= sc[j] == pc;
        s.notes[(size_t) n] = in ? NoteStatus::Legal : NoteStatus::Illegal;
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

    TuneEngine eng;
    eng.prepare (sr, ch);
    eng.setSettings (s);

    FILE* fm = metersPath.empty() ? nullptr : std::fopen (metersPath.c_str(), "w");
    if (fm) std::fprintf (fm, "time,voiced,detected,target,in_cents,out_cents,shift,delay\n");

    for (size_t pos = 0; pos < frames; pos += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, frames - pos);
        float* ptrs[2] = { data[0].data() + pos, ch > 1 ? data[1].data() + pos : nullptr };
        eng.process (ptrs, n);
        if (fm)
        {
            const auto& m = eng.getMeters();
            std::fprintf (fm, "%.4f,%d,%.4f,%d,%.2f,%.2f,%.4f,%.1f\n", (double) (pos + (size_t) n) / sr, m.voiced ? 1 : 0,
                          m.detectedMidi, m.targetNote, m.inputCents, m.outputCents, m.shiftSemis, eng.currentDelaySamples());
        }
    }
    if (fm) std::fclose (fm);

    for (size_t i = 0; i < frames; ++i)
        for (int c = 0; c < ch; ++c) inter[i * (size_t) ch + (size_t) c] = data[(size_t) c][i];
    FILE* fo = std::fopen (argv[2], "wb");
    std::fwrite (inter.data(), sizeof (float), inter.size(), fo);
    std::fclose (fo);
    return 0;
}
