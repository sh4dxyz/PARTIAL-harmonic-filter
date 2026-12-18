#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "Partials.h"
#include "Biquad.h"

class PartialAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int ringSize = 16384, fftOrder = 12, fftSize = 1 << fftOrder, numBins = fftSize / 2;

    PartialAudioProcessor();
    ~PartialAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PARTIAL"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- partagé avec l'éditeur / le thread d'analyse ---
    juce::AudioProcessorValueTreeState apvts;
    std::array<float, ringSize> ring {};
    std::atomic<int> writePos { 0 };
    std::atomic<double> sampleRateAtomic { 44100.0 };
    std::atomic<float> detectedF0 { 0.f }, detectedConf { 0.f }, displayF0 { 110.f };

    bool copySpectrum (std::array<float, numBins>& dest) const;   // dB, bins linéaires
    float getConfidence() const { return detectedConf.load(); }

    // Ratio fréquentiel de chaque partiel : H = 1..7, I = ratios mesurés (repli 1.5..7.5 si non détectés)
    float partialRatio (int i) const
    {
        if (partial::isHarmonic (i)) return (float) (i + 1);
        const float r = inharmRatio[(size_t) (i - partial::perBank)].load();
        return r > 1.05f ? r : partial::ratio (i);
    }
    std::array<std::atomic<float>, partial::perBank> inharmRatio;   // 0 = non détecté
    std::atomic<float> residual { 0.f };                            // énergie non classifiée (0..1)

    std::atomic<float>* timeResParam = nullptr;
    mutable juce::SpinLock spectrumLock;
    std::array<float, numBins> spectrum {};

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float smoothedRatio (int i) const;
    void routeAndMix (juce::AudioBuffer<float>& main, int n, double sr);

    class Analyzer;
    std::unique_ptr<Analyzer> analyzer;

    std::array<std::atomic<float>*, partial::numPartials> gainP {}, onP {}, killP {};
    std::atomic<float>*modeP = nullptr, *freeP = nullptr, *scP = nullptr;
    std::atomic<float> *dryP = nullptr, *fxRetP = nullptr, *movRateP = nullptr;
    std::array<std::atomic<float>*, partial::numPartials> isoP {};
    std::array<std::array<std::atomic<float>*, 3>, partial::numPartials> sendP {};

    // routage FX libre
    std::array<Biquad, partial::numPartials> bpFilters;
    std::array<float, partial::perBank> ratioSm {};
    juce::AudioBuffer<float> fxBus[3], isoBuf, tmpBuf;
    int fxCapacity = 0;
    juce::Reverb reverb;
    std::vector<float> spreadBuf;
    int spreadPos = 0;
    float lfoPhase = 0.f;

    std::array<Biquad, partial::numPartials> filters;
    std::array<bool, partial::numPartials> active {};
    float smoothedF0 = 0.f, lastTarget = 110.f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PartialAudioProcessor)
};
