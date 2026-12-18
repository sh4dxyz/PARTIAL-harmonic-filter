#include "PluginProcessor.h"
#include "PluginEditor.h"

// ---------------------------------------------------------------------------
// Thread d'analyse : pitch tracking (YIN) + spectre FFT, hors du thread audio.
// ---------------------------------------------------------------------------
class PartialAudioProcessor::Analyzer : public juce::Thread
{
public:
    explicit Analyzer (PartialAudioProcessor& o)
        : juce::Thread ("PARTIAL analysis"), owner (o), fft (fftOrder),
          window ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann) {}

    void run() override
    {
        while (! threadShouldExit())
        {
            const int ms = partial::timeResMs ((int) owner.timeResParam->load());
            wait (juce::jmax (5, ms));
            analyse (ms);
        }
    }

private:
    void analyse (int ms)
    {
        const double sr = owner.sampleRateAtomic.load();
        const int w = owner.writePos.load();
        for (int i = 0; i < fftSize; ++i)
            buf[(size_t) i] = owner.ring[(size_t) ((w - fftSize + i) & (ringSize - 1))];

        detectPitch (sr, ms);

        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastFft >= 16)
        {
            lastFft = now;
            std::fill (fftData.begin(), fftData.end(), 0.f);
            std::copy (buf.begin(), buf.end(), fftData.begin());
            window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
            fft.performFrequencyOnlyForwardTransform (fftData.data());
            const juce::SpinLock::ScopedLockType sl (owner.spectrumLock);
            for (int i = 0; i < numBins; ++i)
            {
                const float mag = fftData[(size_t) i] / (float) (fftSize * 0.25f);
                owner.spectrum[(size_t) i] = juce::Decibels::gainToDecibels (mag, -120.f);
            }
        }
    }

    // YIN (de Cheveigné & Kawahara, 2002). La fenêtre croît avec TIME RESOLUTION.
    void detectPitch (double sr, int ms)
    {
        const int tauMax = (int) juce::jmin (1500.0, sr / 50.0);
        const int tauMin = juce::jmax (2, (int) (sr / 2000.0));
        const int win = juce::jlimit (512, 2048, (int) (ms * sr / 1000.0 * 2.0));
        const int start = fftSize - (win + tauMax);
        if (start < 0) return;
        const float* x = buf.data() + start;

        double energy = 0;
        for (int j = 0; j < win; ++j) energy += (double) x[j] * x[j];
        if (energy / win < 1e-8) { owner.detectedConf.store (0.f); return; }

        cmnd.assign ((size_t) tauMax + 1, 1.f);
        double running = 0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double d = 0;
            for (int j = 0; j < win; ++j) { const double e = (double) x[j] - x[j + tau]; d += e * e; }
            running += d;
            cmnd[(size_t) tau] = running > 0 ? (float) (d * tau / running) : 1.f;
        }

        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (cmnd[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau]) ++tau;
                best = tau; break;
            }
        }
        if (best < 0)
        {
            float m = 1e9f;
            for (int tau = tauMin; tau < tauMax; ++tau)
                if (cmnd[(size_t) tau] < m) { m = cmnd[(size_t) tau]; best = tau; }
        }
        if (best < 1 || best >= tauMax) { owner.detectedConf.store (0.f); return; }

        float tauF = (float) best;
        const float s0 = cmnd[(size_t) best - 1], s1 = cmnd[(size_t) best], s2 = cmnd[(size_t) best + 1];
        const float den = s0 + s2 - 2.f * s1;
        if (std::abs (den) > 1e-9f) tauF += 0.5f * (s0 - s2) / den;

        owner.detectedF0.store ((float) (sr / tauF));
        owner.detectedConf.store (juce::jlimit (0.f, 1.f, 1.f - s1));
    }

    PartialAudioProcessor& owner;
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::array<float, fftSize> buf {};
    std::array<float, fftSize * 2> fftData {};
    std::vector<float> cmnd;
    juce::uint32 lastFft = 0;
};

// ---------------------------------------------------------------------------
PartialAudioProcessor::PartialAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARTIAL", createLayout())
{
    for (int i = 0; i < partial::numPartials; ++i)
    {
        gainP[(size_t) i] = apvts.getRawParameterValue (partial::id (i, "gain"));
        onP[(size_t) i]   = apvts.getRawParameterValue (partial::id (i, "on"));
        killP[(size_t) i] = apvts.getRawParameterValue (partial::id (i, "kill"));
    }
    modeP = apvts.getRawParameterValue ("mode");
    freeP = apvts.getRawParameterValue ("freefreq");
    scP   = apvts.getRawParameterValue ("sidechain");
    timeResParam = apvts.getRawParameterValue ("timeres");

    analyzer = std::make_unique<Analyzer> (*this);
    analyzer->startThread (juce::Thread::Priority::low);
}

PartialAudioProcessor::~PartialAudioProcessor()
{
    analyzer->stopThread (2000);
}

juce::AudioProcessorValueTreeState::ParameterLayout PartialAudioProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    for (int i = 0; i < partial::numPartials; ++i)
    {
        const auto n = partial::label (i);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { partial::id (i, "gain"), 1 }, n + " Gain",
                                                      NormalisableRange<float> (-24.f, 24.f, 0.01f), 0.f,
                                                      AudioParameterFloatAttributes().withLabel ("dB")));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { partial::id (i, "on"), 1 }, n + " On", true));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { partial::id (i, "kill"), 1 }, n + " Kill", false));
    }
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Tracking Mode",
                                                   StringArray { "MONO", "POLY", "FREE" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "freefreq", 1 }, "Free Root",
                                                  NormalisableRange<float> (20.f, 2000.f, 0.01f, 0.4f), 110.f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "view", 1 }, "View",
                                                   StringArray { "STATIC", "MOVE", "FINE ADJUST" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "timeres", 1 }, "Time Resolution", partial::timeResLabels(), 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "gainres", 1 }, "Gain Resolution", partial::gainResLabels(), 3));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "sidechain", 1 }, "Sidechain Detect", false));
    return l;
}

bool PartialAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (l.getMainInputChannelSet() != out) return false;
    const auto sc = l.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
}

void PartialAudioProcessor::prepareToPlay (double sr, int)
{
    sampleRateAtomic.store (sr);
    for (auto& f : filters) { f = Biquad(); }
    smoothedF0 = 0.f;
}

bool PartialAudioProcessor::copySpectrum (std::array<float, numBins>& dest) const
{
    const juce::SpinLock::ScopedTryLockType sl (spectrumLock);
    if (! sl.isLocked()) return false;
    dest = spectrum;
    return true;
}

void PartialAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const double sr = getSampleRate();
    auto main = getBusBuffer (buffer, true, 0);

    // 1) source d'analyse : entrée principale ou sidechain externe
    const bool useSC = scP->load() > 0.5f && getBusCount (true) > 1 && getBus (true, 1) != nullptr
                       && getBus (true, 1)->isEnabled();
    {
        auto src = getBusBuffer (buffer, true, useSC ? 1 : 0);
        const float* l = src.getReadPointer (0);
        const float* r = src.getNumChannels() > 1 ? src.getReadPointer (1) : l;
        int w = writePos.load();
        for (int i = 0; i < n; ++i)
            ring[(size_t) ((w + i) & (ringSize - 1))] = 0.5f * (l[i] + r[i]);
        writePos.store ((w + n) & (ringSize - 1));
    }

    // 2) fréquence de référence
    float target = lastTarget;
    if ((int) modeP->load() == 2)
        target = freeP->load();
    else if (detectedConf.load() > 0.6f && detectedF0.load() > 20.f)
        target = detectedF0.load();
    lastTarget = target;
    smoothedF0 = smoothedF0 <= 0.f ? target : smoothedF0 + 0.35f * (target - smoothedF0);
    displayF0.store (smoothedF0);

    // 3) filtres par partiel
    for (int i = 0; i < partial::numPartials; ++i)
    {
        const size_t k = (size_t) i;
        const double f = (double) smoothedF0 * partial::ratio (i);
        const bool kill = killP[k]->load() > 0.5f;
        const float g = gainP[k]->load();
        active[k] = onP[k]->load() > 0.5f && f < 0.45 * sr && (kill || std::abs (g) > 0.01f);
        if (active[k]) filters[k].setPeaking (sr, f, kill ? -60.0 : (double) g, kill ? 10.0 : 5.0);
        else           filters[k].setIdentity();
    }
    for (int i = 0; i < partial::numPartials; ++i)
        if (active[(size_t) i])
            for (int ch = 0; ch < juce::jmin (2, main.getNumChannels()); ++ch)
                filters[(size_t) i].process (main.getWritePointer (ch), n, ch);
}

juce::AudioProcessorEditor* PartialAudioProcessor::createEditor() { return new PartialAudioProcessorEditor (*this); }

void PartialAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void PartialAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PartialAudioProcessor(); }
