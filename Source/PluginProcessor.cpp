#include "PluginProcessor.h"
#include "SwaranaEditor.h"
#include <BinaryData.h>
#include <mutex>

using namespace tanpura;

//==============================================================================
namespace
{
    // index 0..11 = Sa, komal Re, Re, komal Ga, Ga, Ma, Teevra Ma, Pa, komal Dha, Dha, komal Ni, Ni
    const char* const kHindustani[12] = { "Sa", "komal Re", "Re", "komal Ga", "Ga", "Ma", "Teevra Ma",
                                          "Pa", "komal Dha", "Dha", "komal Ni", "Ni" };
    const char* const kCarnaticFull[12] = { "Shadjam", "Shuddha Rishabham", "Chatusruti Rishabham", "Sadharana Gandharam",
                                            "Antara Gandharam", "Shuddha Madhyamam", "Prati Madhyamam", "Panchamam",
                                            "Shuddha Dhaivatam", "Chatusruti Dhaivatam", "Kaisika Nishadam", "Kakali Nishadam" };
    const char* const kCarnaticShort[12] = { "Sa", "Ri1", "Ri2", "Ga2", "Ga3", "Ma1", "Ma2", "Pa", "Dha1", "Dha2", "Ni2", "Ni3" };
}

juce::StringArray TanpuraAudioProcessor::degreeNames (int notation)
{
    juce::StringArray a;
    for (int i = 0; i < 12; ++i)
        a.add (notation == 0 ? juce::String (kHindustani[i])
                             : (i == 0 ? juce::String ("Sa (Shadjam)") : juce::String (kCarnaticShort[i]) + "  " + kCarnaticFull[i]));
    a.add ("Off");
    return a;
}

juce::StringArray TanpuraAudioProcessor::saRootNames (int notation)
{
    static const char* kBlack[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* kHind[12] = { "Safed 1", "Kali 1", "Safed 2", "Kali 2", "Safed 3", "Safed 4", "Kali 3", "Safed 5", "Kali 4", "Safed 6", "Kali 5", "Safed 7" };
    static const char* kCarn[12] = { "1 Kattai", "1.5 Kattai", "2 Kattai", "2.5 Kattai", "3 Kattai", "4 Kattai", "4.5 Kattai", "5 Kattai", "5.5 Kattai", "6 Kattai", "6.5 Kattai", "7 Kattai" };
    juce::StringArray a;
    for (int i = 0; i < 12; ++i) a.add (juce::String (kBlack[i]) + "  (" + (notation == 0 ? kHind[i] : kCarn[i]) + ")");
    return a;
}

juce::StringArray TanpuraAudioProcessor::octaveNames()
{
    return { "Ati-Mandra", "Mandra", "Madhya", "Tara" };
}

static std::vector<TanpuraPreset> buildPresets (int notation)
{
    // degree: 0 Sa .. 11 Ni, 12 off      octave: 0 ati-mandra, 1 mandra, 2 madhya, 3 tara
    std::vector<TanpuraPreset> v;
    const bool carn = notation != 0;
    // most common first-string choices first
    const int order[12] = { 7, 5, 11, 10, 6, 0, 1, 2, 3, 4, 8, 9 };

    auto add = [&] (const juce::String& cat, const juce::String& name, std::initializer_list<std::pair<int, int>> st)
    {
        TanpuraPreset pr;  pr.category = cat;  pr.name = name;
        int i = 0;
        for (auto& q : st) { pr.degree[i] = q.first; pr.octave[i] = q.second; ++i; }
        for (; i < tanpura::kMaxStrings; ++i) { pr.degree[i] = 12; pr.octave[i] = 2; }
        v.push_back (pr);
    };
    // pat = short syllable used inside the string pattern, head = name shown first (Carnatic: full name + short form)
    auto pat  = [&] (int x) { return juce::String (carn ? kCarnaticShort[x] : kHindustani[x]); };
    auto head = [&] (int x) { return carn ? juce::String (kCarnaticFull[x]) + " (" + kCarnaticShort[x] + ")" : juce::String (kHindustani[x]); };
    const juce::String madhya = carn ? "Madhya" : "Madhya";

    for (int k = 0; k < 12; ++k)                       // 4 strings: X Sa Sa Sa(low)
    {
        const int x = order[k];
        add ("4 Strings  -  Standard (1st string low)", x == 0 ? head (0) + "  -  Sa Sa Sa Sa" : head (x) + "  -  Sa " + pat (x) + " Sa Sa",
             { { x, x == 0 ? 2 : 1 }, { 0, 2 }, { 0, 2 }, { 0, 1 } });
    }
    for (int k = 0; k < 12; ++k)                       // 4 strings, X in madhya octave
    {
        const int x = order[k];  if (x == 0) continue;
        add ("4 Strings  -  1st string in Madhya (brighter)", head (x) + " (" + madhya + ")  -  Sa " + pat (x) + " Sa Sa", { { x, 2 }, { 0, 2 }, { 0, 2 }, { 0, 1 } });
    }
    for (int k = 0; k < 12; ++k)                       // 3 strings
    {
        const int x = order[k];
        add ("3 Strings  -  Lighter drone", x == 0 ? head (0) + "  -  Sa Sa Sa" : head (x) + "  -  Sa " + pat (x) + " Sa", { { x, x == 0 ? 2 : 1 }, { 0, 2 }, { 0, 1 } });
    }
    for (int k = 0; k < 12; ++k)                       // 2 strings
    {
        const int x = order[k];
        if (x == 0) add ("2 Strings  -  Minimal", head (0) + "  -  Sa Sa", { { 0, 2 }, { 0, 1 } });
        else        add ("2 Strings  -  Minimal", head (x) + "  -  Sa " + pat (x), { { x, 1 }, { 0, 2 } });
    }
    for (int k = 0; k < 12; ++k)                       // deep: adds an ati-mandra Sa
    {
        const int x = order[k];
        add ("5 Strings  -  Deep (extra low Sa)", head (x) + "  -  Low Sa + Sa " + pat (x) + " Sa Sa",
             { { x, x == 0 ? 2 : 1 }, { 0, 2 }, { 0, 2 }, { 0, 1 }, { 0, 0 } });
    }
    for (int a = 1; a < 12; ++a)                       // 5 strings: X Y Sa Sa Sa(low)
        for (int b = a + 1; b < 12; ++b)
            add ("5 Strings  -  Two swaras (e.g. Pa + Ma)", pat (a) + " + " + pat (b) + "  -  Sa " + pat (a) + " " + pat (b) + " Sa Sa",
                 { { a, 1 }, { b, 1 }, { 0, 2 }, { 0, 2 }, { 0, 1 } });
    return v;
}

const std::vector<TanpuraPreset>& TanpuraAudioProcessor::presets (int notation)
{
    static const std::vector<TanpuraPreset> lists[2] = { buildPresets (0), buildPresets (1) };
    return lists[notation != 0 ? 1 : 0];
}

int TanpuraAudioProcessor::findMatchingPreset() const
{
    const auto& list = presets();
    int deg[tanpura::kMaxStrings], oct[tanpura::kMaxStrings];
    for (int i = 0; i < tanpura::kMaxStrings; ++i)
    {
        const juce::String n (i + 1);
        deg[i] = (int) get (("s" + n + "Deg").toRawUTF8());
        oct[i] = (int) get (("s" + n + "Oct").toRawUTF8());
    }
    for (size_t k = 0; k < list.size(); ++k)
    {
        bool ok = true;
        for (int i = 0; i < tanpura::kMaxStrings && ok; ++i)
            ok = list[k].degree[i] == deg[i] && (deg[i] == 12 || list[k].octave[i] == oct[i]);
        if (ok) return (int) k;
    }
    return -1;
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout TanpuraAudioProcessor::createLayout()
{
    using P = juce::ParameterID;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto fl = [&] (const char* id, const char* name, float lo, float hi, float def, float skew = 1.0f,
                   const char* label = "")
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            P { id, 1 }, name, juce::NormalisableRange<float> (lo, hi, 0.0f, skew), def,
            juce::AudioParameterFloatAttributes().withLabel (label)));
    };
    auto ch = [&] (const char* id, const char* name, juce::StringArray items, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (P { id, 1 }, name, items, def));
    };
    auto bo = [&] (const char* id, const char* name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (P { id, 1 }, name, def));
    };

    // ---- global / Sa ----
    bo ("run", "Run", true);
    ch ("mode", "Mode", { "Free Run", "MIDI Gate" }, 0);
    bo ("midiFollow", "Sa Follows MIDI", false);
    ch ("notation", "Notation", { "Hindustani", "Carnatic" }, 0);
    ch ("saRoot", "Sa Note", saRootNames (0), 1);
    ch ("saOct", "Sa Octave", { "Oct 1", "Oct 2", "Oct 3", "Oct 4", "Oct 5" }, 2);
    fl ("saCents", "Sa Fine Tune", -100.0f, 100.0f, 0.0f, 1.0f, "ct");
    fl ("a4", "A4 Reference", 400.0f, 480.0f, 440.0f, 1.0f, "Hz");
    ch ("tuning", "Tuning", { "Just Intonation", "Equal Temperament", "Pythagorean" }, 0);

    // ---- strings ----
    const int defDeg[6] = { 7, 0, 0, 0, 12, 12 };
    const int defOct[6] = { 1, 2, 2, 1, 2, 2 };
    for (int i = 0; i < kMaxStrings; ++i)
    {
        const juce::String n (i + 1);
        layout.add (std::make_unique<juce::AudioParameterChoice> (P { "s" + n + "Deg", 1 }, "String " + n + " Swara", degreeNames(), defDeg[i]));
        layout.add (std::make_unique<juce::AudioParameterChoice> (P { "s" + n + "Oct", 1 }, "String " + n + " Octave", octaveNames(), defOct[i]));
        layout.add (std::make_unique<juce::AudioParameterFloat> (P { "s" + n + "Cents", 1 }, "String " + n + " Fine", juce::NormalisableRange<float> (-50.0f, 50.0f), 0.0f,
                                                                   juce::AudioParameterFloatAttributes().withLabel ("ct")));
        layout.add (std::make_unique<juce::AudioParameterFloat> (P { "s" + n + "Level", 1 }, "String " + n + " Level", juce::NormalisableRange<float> (0.0f, 1.0f), 0.85f));
    }

    // ---- sound ----
    fl ("cycle",     "Cycle Length",   1.0f, 16.0f, 5.0f, 0.6f, "s");
    fl ("gap",       "Cycle Gap",      0.0f, 0.6f, 0.2f);
    ch ("order",     "Pluck Order",    { "Traditional", "Reverse", "Ping-Pong", "Random" }, 0);
    fl ("humanize",  "Humanize",       0.0f, 1.0f, 0.25f);
    fl ("pluck",     "Pluck Strength", 0.0f, 1.0f, 0.70f);
    fl ("pluckPos",  "Pluck Position", 0.05f, 0.5f, 0.20f);
    fl ("bright",    "Brightness",     0.0f, 1.0f, 0.60f);
    fl ("sustain",   "Sustain",        1.0f, 40.0f, 12.0f, 0.5f, "s");
    fl ("jivari",    "Jivari",         0.0f, 1.0f, 0.60f);
    fl ("swell",     "Jivari Swell",   0.1f, 3.0f, 0.80f, 0.6f, "s");
    fl ("body",      "Body",           0.0f, 1.0f, 0.40f);
    fl ("width",     "Width",          0.0f, 1.0f, 0.70f);
    fl ("reverb",    "Reverb",         0.0f, 1.0f, 0.20f);
    fl ("release",   "Release",        0.3f, 10.0f, 3.0f, 0.5f, "s");
    fl ("gain",      "Output",         -24.0f, 12.0f, -6.0f, 1.0f, "dB");

    // ---- front-panel macros ----
    ch ("source",    "Sound Source",   { "Sampled", "Modelled" }, 0);
    ch ("timbre",    "Tanpura Mode",   { "Deep", "Classic", "Bright" }, 1);

    return layout;
}


//==============================================================================
// Sample bank: FLAC blobs embedded in BinaryData, decoded once (shared by all instances).
namespace
{
    struct BankHolder
    {
        std::mutex m;
        std::unique_ptr<SampleBank> bank;
        const SampleBank* load()
        {
            std::lock_guard<std::mutex> lk (m);
            if (bank != nullptr) return bank.get();
            auto b = std::make_unique<SampleBank>();
            const auto* d = reinterpret_cast<const uint8_t*> (BinaryData::swarana_bank_bin);
            const int total = BinaryData::swarana_bank_binSize;
            if (total < 16 || std::memcmp (d, "SWBK", 4) != 0) return nullptr;
            uint32_t count; std::memcpy (&count, d + 8, 4);
            const size_t entrySize = 30, tabStart = 16, blobStart = tabStart + entrySize * count;
            juce::FlacAudioFormat flac;
            for (uint32_t i = 0; i < count; ++i)
            {
                const uint8_t* e = d + tabStart + entrySize * i;
                SampleEntry se; uint32_t ls, le, frames, off, sz; float f0, slope;
                se.reg = e[0]; se.key = e[1];
                std::memcpy (&f0, e + 2, 4); std::memcpy (&ls, e + 6, 4); std::memcpy (&le, e + 10, 4);
                std::memcpy (&slope, e + 14, 4); std::memcpy (&frames, e + 18, 4);
                std::memcpy (&off, e + 22, 4); std::memcpy (&sz, e + 26, 4);
                if (blobStart + off + sz > (size_t) total) continue;
                std::unique_ptr<juce::AudioFormatReader> rd (flac.createReaderFor (
                    new juce::MemoryInputStream (d + blobStart + off, sz, false), true));
                if (rd == nullptr || rd->numChannels < 1) continue;
                const int n = (int) rd->lengthInSamples;
                juce::AudioBuffer<float> tmp (2, n);
                rd->read (&tmp, 0, n, 0, true, true);
                if (rd->numChannels == 1) tmp.copyFrom (1, 0, tmp, 0, 0, n);
                se.data.resize ((size_t) n * 2);
                for (int k = 0; k < n; ++k)
                {
                    se.data[(size_t) 2 * k]     = (int16_t) juce::jlimit (-32768, 32767, juce::roundToInt (tmp.getSample (0, k) * 32768.0f));
                    se.data[(size_t) 2 * k + 1] = (int16_t) juce::jlimit (-32768, 32767, juce::roundToInt (tmp.getSample (1, k) * 32768.0f));
                }
                se.f0 = f0; se.loopStart = (int) ls; se.loopEnd = (int) std::min<uint32_t> (le, (uint32_t) n);
                se.slopeDbPerSec = slope; se.sr = rd->sampleRate; se.frames = n;
                if (se.loopEnd - se.loopStart < 64) continue;
                b->entries.push_back (std::move (se));
            }
            bank = std::move (b);
            return bank.get();
        }
    };
    std::atomic<const SampleBank*> gBank { nullptr };
    std::atomic<bool> gBankDone { false };            // set once the decode attempt has finished (even if it failed)
    BankHolder& bankHolder() { static BankHolder h; return h; }
}

bool TanpuraAudioProcessor::samplesLoaded() { auto* b = gBank.load (std::memory_order_acquire); return b != nullptr && b->ready(); }

//==============================================================================
TanpuraAudioProcessor::TanpuraAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    if (gBank.load (std::memory_order_acquire) == nullptr)
        juce::Thread::launch ([] { gBank.store (bankHolder().load(), std::memory_order_release); gBankDone.store (true, std::memory_order_release); });
    for (auto& a : stringActivity) a.store (0.0f);
    for (auto& a : stringHzDisplay) a.store (0.0f);
}

bool TanpuraAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TanpuraAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    lastGain = juce::Decibels::decibelsToGain (get ("gain"));
    heldNotes = 0;
}

void TanpuraAudioProcessor::setChoice (const juce::String& id, int index)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
}

void TanpuraAudioProcessor::applyPreset (int index)
{
    const auto& list = presets();
    if (index < 0 || index >= (int) list.size()) return;
    const auto& pr = list[(size_t) index];
    for (int i = 0; i < kMaxStrings; ++i)
    {
        const juce::String n (i + 1);
        setChoice ("s" + n + "Deg", pr.degree[i]);
        setChoice ("s" + n + "Oct", pr.octave[i]);
    }
}

//==============================================================================
void TanpuraAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())                          { ++heldNotes; lastNote = m.getNoteNumber(); }
        else if (m.isNoteOff())                    { heldNotes = std::max (0, heldNotes - 1); }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { heldNotes = 0; }
    }

    // ---- Sa ----
    const int root = (int) get ("saRoot");
    const int oct  = (int) get ("saOct");
    double midiNote = 12.0 * (oct + 2) + root;      // "Oct 3" -> C3 = MIDI 48 = 130.8 Hz
    if (get ("midiFollow") > 0.5f && lastNote >= 0) midiNote = (double) lastNote;
    const double a4   = (double) get ("a4");
    const double saHz = a4 * std::pow (2.0, (midiNote - 69.0) / 12.0) * std::pow (2.0, (double) get ("saCents") / 1200.0);
    saHzDisplay.store ((float) saHz);

    // ---- engine parameters ----
    EngineParams p;
    const int system = (int) get ("tuning");
    for (int i = 0; i < kMaxStrings; ++i)
    {
        const juce::String s (i + 1);
        const int deg = (int) get (("s" + s + "Deg").toRawUTF8());
        const int oc  = (int) get (("s" + s + "Oct").toRawUTF8()) - 2;           // -2..+1
        const double cents = (double) get (("s" + s + "Cents").toRawUTF8());
        auto& st = p.str[(size_t) i];
        st.on    = deg < 12;
        st.freq  = (float) tuning::stringHz (saHz, std::min (deg, 11), oc, cents, system);
        st.level = get (("s" + s + "Level").toRawUTF8());
        if (st.level <= 0.0001f) st.on = false;
    }

    for (int i = 0; i < kMaxStrings; ++i)
        stringHzDisplay[(size_t) i].store (p.str[(size_t) i].on ? p.str[(size_t) i].freq : 0.0f);

    const bool gateMode = (int) get ("mode") == 1;
    p.run           = get ("run") > 0.5f && (! gateMode || heldNotes > 0);
    p.cycleSec      = get ("cycle");
    p.gap           = get ("gap");
    p.order         = (int) get ("order");
    p.humanize      = get ("humanize");
    p.pluckStrength = get ("pluck");
    p.pluckPos      = get ("pluckPos");
    p.brightness    = get ("bright");
    p.sustainSec    = get ("sustain");
    p.jivari        = get ("jivari");
    p.swellSec      = get ("swell");
    p.body          = get ("body");
    p.width         = get ("width");
    p.releaseSec    = get ("release");

    // Tanpura Mode macro: offsets on top of the Sound knobs
    const int tb = (int) get ("timbre");
    auto c01 = [] (float v) { return juce::jlimit (0.0f, 1.0f, v); };
    if (tb == 0)      { p.brightness = c01 (p.brightness - 0.25f); p.body = c01 (p.body + 0.25f); p.sustainSec *= 1.3f; }
    else if (tb == 2) { p.brightness = c01 (p.brightness + 0.25f); p.jivari = c01 (p.jivari + 0.20f); p.body = c01 (p.body - 0.15f); }
    p.useSamples = (int) get ("source") == 0;
    p.sampleReg  = tb;                       // Deep -> Low, Classic -> Mid, Bright -> High samples
    p.bankPending = p.useSamples && ! gBankDone.load (std::memory_order_acquire);   // bank still decoding: stay silent instead of playing the modelled voice
    engine.setBank (gBank.load (std::memory_order_acquire));
    engine.setParams (p);

    if (buffer.getNumChannels() < 2) return;
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    engine.process (L, R, n);

    // ---- reverb ----
    const float rv = get ("reverb");
    if (rv > 0.001f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.62f; rp.damping = 0.45f; rp.width = 1.0f; rp.freezeMode = 0.0f;
        // juce::Reverb internally scales dry x2 and wet x3, so these give ~unity dry and a gentle wet blend
        rp.wetLevel = rv * 0.10f; rp.dryLevel = 0.5f;
        reverb.setParameters (rp);
        reverb.processStereo (L, R, n);
    }

    // ---- output gain (ramped) ----
    const float g = juce::Decibels::decibelsToGain (get ("gain"));
    buffer.applyGainRamp (0, n, lastGain, g);
    lastGain = g;

    outputPeakL.store (buffer.getMagnitude (0, 0, n));
    outputPeakR.store (buffer.getMagnitude (1, 0, n));
    outputPeak.store (std::max (outputPeakL.load(), outputPeakR.load()));
    for (int i = 0; i < kMaxStrings; ++i)
        stringActivity[(size_t) i].store (std::sqrt (engine.stringEnergy (i)));
}

//==============================================================================
juce::AudioProcessorEditor* TanpuraAudioProcessor::createEditor()
{
    return new SwaranaEditor (*this);
}

void TanpuraAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void TanpuraAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TanpuraAudioProcessor();
}
