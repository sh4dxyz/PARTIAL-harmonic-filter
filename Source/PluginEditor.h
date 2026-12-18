#pragma once
#include "PluginProcessor.h"

// Fond spectral interactif : spectre, lignes H/I, courbe d'EQ, nœuds de contrôle.
class SpectrumView : public juce::Component, private juce::Timer
{
public:
    explicit SpectrumView (PartialAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    std::function<void (int)> onSelect;
    void toggleCapture() { hasRef = ! hasRef; if (hasRef) ref = shown; }
    int selected = 0;

private:
    void timerCallback() override;
    float xForFreq (float f) const;
    float yForGain (float g) const;
    float gainForY (float y) const;
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (36.f, 14.f); }
    juce::RangedAudioParameter* gainParam (int i) const;
    int nodeAt (juce::Point<float>) const;

    PartialAudioProcessor& proc;
    std::array<float, PartialAudioProcessor::numBins> shown {}, ref {};
    std::array<float, partial::numPartials> shownRatio {};
    float shownF0 = 110.f, fLo = 20.f, fHi = 20000.f;
    bool hasRef = false;
    int dragging = -1;
};

class PartialAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PartialAudioProcessorEditor (PartialAudioProcessor&);
    ~PartialAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectPartial (int i);
    void setView (int v);

    PartialAudioProcessor& proc;
    SpectrumView spectrum;

    juce::TextButton viewButtons[3], captureButton { "CAPTURE" };
    juce::ComboBox zoomBox;
    juce::ToggleButton freezeButton { "FREEZE" }, isoButton { "SOLO" };
    juce::Slider sendSliders[3], dryDlider, fxRetSlider, movRateSlider;
    juce::Label fxLabels[3], dryLabel, retLabel, rateLabel, residualLabel;
    juce::ComboBox modeBox, timeResBox, gainResBox;
    juce::ToggleButton scButton { "SIDECHAIN" }, onButton { "ON" }, killButton { "KILL" };
    juce::Slider gainSlider, freeSlider;
    juce::Label partialLabel, freqLabel, trackLabel;

    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<CA> modeAtt, timeAtt, gainResAtt, zoomAtt;
    std::unique_ptr<BA> scAtt, onAtt, killAtt, freezeAtt, isoAtt;
    std::unique_ptr<SA> gainAtt, freeAtt, sendAtt[3], dryAtt, retAtt, rateAtt;
    int selected = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PartialAudioProcessorEditor)
};
