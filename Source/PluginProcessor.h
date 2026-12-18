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

    std::atomic<float>* timeResParam = nullptr;
    mutable juce::SpinLock spectrumLock;
    std::array<float, numBins> spectrum {};

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    class Analyzer;
    std::unique_ptr<Analyzer> analyzer;

    std::array<std::atomic<float>*, partial::numPartials> gainP {}, onP {}, killP {};
    std::atomic<float>*modeP = nullptr, *freeP = nullptr, *scP = nullptr;

    std::array<Biquad, partial::numPartials> filters;
    std::array<bool, partial::numPartials> active {};
    float smoothedF0 = 0.f, lastTarget = 110.f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PartialAudioProcessor)
};
