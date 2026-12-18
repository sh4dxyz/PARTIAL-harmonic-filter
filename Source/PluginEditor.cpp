#include "PluginEditor.h"

namespace
{
    const juce::Colour kBg (0xff101216), kGrey (0xff7b8590), kTurq (0xff2ee6d0),
                       kOrange (0xffff9a3c), kViolet (0xffa77bff), kWhite (0xffffffff);
    constexpr float kMinF = 20.f, kMaxF = 20000.f, kRangeDb = 24.f, kSpecMin = -100.f;
}

// ===========================================================================
SpectrumView::SpectrumView (PartialAudioProcessor& p) : proc (p)
{
    shown.fill (kSpecMin);
    startTimerHz (30);
}

float SpectrumView::xForFreq (float f) const
{
    auto a = plotArea();
    return a.getX() + a.getWidth() * std::log (juce::jlimit (kMinF, kMaxF, f) / kMinF) / std::log (kMaxF / kMinF);
}
float SpectrumView::yForGain (float g) const
{
    auto a = plotArea();
    return a.getCentreY() - g / kRangeDb * (a.getHeight() * 0.5f);
}
float SpectrumView::gainForY (float y) const
{
    auto a = plotArea();
    return juce::jlimit (-kRangeDb, kRangeDb, (a.getCentreY() - y) / (a.getHeight() * 0.5f) * kRangeDb);
}
juce::RangedAudioParameter* SpectrumView::gainParam (int i) const
{
    return proc.apvts.getParameter (partial::id (i, "gain"));
}

int SpectrumView::nodeAt (juce::Point<float> pt) const
{
    int best = -1; float bestD = 18.f;
    for (int i = 0; i < partial::numPartials; ++i)
    {
        const float f = shownF0 * partial::ratio (i);
        if (f > kMaxF) continue;
        const float d = pt.getDistanceFrom ({ xForFreq (f), yForGain (*proc.apvts.getRawParameterValue (partial::id (i, "gain"))) });
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void SpectrumView::timerCallback()
{
    const int view = (int) proc.apvts.getRawParameterValue ("view")->load();
    if (view != 0)   // STATIC = spectre et positions figés au moment du passage en STATIC
    {
        proc.copySpectrum (shown);
        shownF0 = proc.displayF0.load();
    }
    repaint();
}

void SpectrumView::paint (juce::Graphics& g)
{
    auto a = plotArea();
    g.setColour (kBg.brighter (0.05f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    g.setFont (11.f);

    // échelles
    for (float f : { 20.f, 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f, 20000.f })
    {
        const float x = xForFreq (f);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.setColour (kGrey); g.drawText (f >= 1000.f ? juce::String (f / 1000.f) + "k" : juce::String ((int) f),
                                          (int) x - 20, (int) a.getBottom() - 1, 40, 14, juce::Justification::centred);
    }
    for (float db = -kRangeDb; db <= kRangeDb; db += 12.f)
    {
        const float y = yForGain (db);
        g.setColour (juce::Colours::white.withAlpha (db == 0.f ? 0.18f : 0.07f)); g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
        g.setColour (kGrey); g.drawText (juce::String ((int) db), 2, (int) y - 7, 32, 14, juce::Justification::right);
    }

    // spectre original (gris)
    const double sr = proc.sampleRateAtomic.load();
    juce::Path sp;
    bool started = false;
    for (int b = 1; b < PartialAudioProcessor::numBins; ++b)
    {
        const float f = (float) (b * sr / PartialAudioProcessor::fftSize);
        if (f < kMinF || f > kMaxF) continue;
        const float y = juce::jmap (juce::jlimit (kSpecMin, 0.f, shown[(size_t) b]), kSpecMin, 0.f, a.getBottom(), a.getY());
        if (! started) { sp.startNewSubPath (xForFreq (f), a.getBottom()); started = true; }
        sp.lineTo (xForFreq (f), y);
    }
    if (started)
    {
        sp.lineTo (a.getRight(), a.getBottom()); sp.closeSubPath();
        g.setColour (kGrey.withAlpha (0.35f)); g.fillPath (sp);
        g.setColour (kGrey); g.strokePath (sp, juce::PathStrokeType (1.f));
    }

    // courbe d'EQ (violet) calculée à partir des paramètres
    std::array<Biquad, partial::numPartials> bq;
    for (int i = 0; i < partial::numPartials; ++i)
    {
        const bool kill = proc.apvts.getRawParameterValue (partial::id (i, "kill"))->load() > 0.5f;
        const bool on = proc.apvts.getRawParameterValue (partial::id (i, "on"))->load() > 0.5f;
        const float gdb = proc.apvts.getRawParameterValue (partial::id (i, "gain"))->load();
        const double f = (double) shownF0 * partial::ratio (i);
        if (on && f < 0.45 * sr) bq[(size_t) i].setPeaking (sr, f, kill ? -60.0 : gdb, kill ? 10.0 : 5.0);
    }
    juce::Path eq;
    for (float x = a.getX(); x <= a.getRight(); x += 2.f)
    {
        const double f = kMinF * std::pow (kMaxF / kMinF, (x - a.getX()) / a.getWidth());
        double db = 0; for (auto& b : bq) db += b.magnitudeDb (f, sr);
        const float y = yForGain (juce::jlimit (-kRangeDb, kRangeDb, (float) db));
        if (x == a.getX()) eq.startNewSubPath (x, y); else eq.lineTo (x, y);
    }
    g.setColour (kViolet); g.strokePath (eq, juce::PathStrokeType (2.f));

    // lignes + nœuds
    for (int i = 0; i < partial::numPartials; ++i)
    {
        const float f = shownF0 * partial::ratio (i);
        if (f > kMaxF) continue;
        const bool sel = i == selected;
        const auto col = partial::isHarmonic (i) ? kTurq : kOrange;
        const float x = xForFreq (f);
        const float gain = proc.apvts.getRawParameterValue (partial::id (i, "gain"))->load();
        const bool off = proc.apvts.getRawParameterValue (partial::id (i, "on"))->load() < 0.5f;
        const bool kill = proc.apvts.getRawParameterValue (partial::id (i, "kill"))->load() > 0.5f;
        g.setColour ((sel ? kWhite : col).withAlpha (off ? 0.2f : (sel ? 0.9f : 0.5f)));
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        const float y = kill ? a.getBottom() - 6.f : yForGain (gain);
        g.setColour (sel ? kWhite : col); g.fillEllipse (x - 6.f, y - 6.f, 12.f, 12.f);
        g.setColour (kBg); g.drawEllipse (x - 6.f, y - 6.f, 12.f, 12.f, 1.5f);
        g.setColour (sel ? kWhite : col);
        g.drawText (partial::label (i), (int) x - 14, (int) a.getY() + 2, 28, 12, juce::Justification::centred);
    }
}

void SpectrumView::mouseDown (const juce::MouseEvent& e)
{
    const int n = nodeAt (e.position);
    if (n < 0) return;
    selected = n; dragging = n;
    if (onSelect) onSelect (n);
    gainParam (n)->beginChangeGesture();
}

void SpectrumView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    float gdb = gainForY (e.position.y);
    const int view = (int) proc.apvts.getRawParameterValue ("view")->load();
    const float step = view == 2 ? partial::gainResDb ((int) proc.apvts.getRawParameterValue ("gainres")->load()) : 0.5f;
    gdb = std::round (gdb / step) * step;
    auto* p = gainParam (dragging);
    p->setValueNotifyingHost (p->convertTo0to1 (gdb));
}

void SpectrumView::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0) gainParam (dragging)->endChangeGesture();
    dragging = -1;
}

void SpectrumView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int n = nodeAt (e.position);
    if (n < 0) return;
    auto* p = gainParam (n);
    p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (0.f)); p->endChangeGesture();
}

// ===========================================================================
PartialAudioProcessorEditor::PartialAudioProcessorEditor (PartialAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), spectrum (p)
{
    setSize (940, 560);
    addAndMakeVisible (spectrum);
    spectrum.onSelect = [this] (int i) { selectPartial (i); };

    const char* names[] { "STATIC", "MOVE", "FINE ADJUST" };
    for (int i = 0; i < 3; ++i)
    {
        viewButtons[i].setButtonText (names[i]);
        viewButtons[i].setClickingTogglesState (false);
        viewButtons[i].onClick = [this, i] { setView (i); };
        addAndMakeVisible (viewButtons[i]);
    }

    modeBox.addItemList ({ "MONO", "POLY", "FREE" }, 1);
    timeResBox.addItemList (partial::timeResLabels(), 1);
    gainResBox.addItemList (partial::gainResLabels(), 1);
    for (auto* c : { &modeBox, &timeResBox, &gainResBox }) addAndMakeVisible (c);
    modeAtt = std::make_unique<CA> (proc.apvts, "mode", modeBox);
    timeAtt = std::make_unique<CA> (proc.apvts, "timeres", timeResBox);
    gainResAtt = std::make_unique<CA> (proc.apvts, "gainres", gainResBox);

    addAndMakeVisible (scButton);
    scAtt = std::make_unique<BA> (proc.apvts, "sidechain", scButton);

    for (auto* t : { &onButton, &killButton }) addAndMakeVisible (t);
    gainSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    gainSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 22);
    gainSlider.setNumDecimalPlacesToDisplay (2);
    addAndMakeVisible (gainSlider);
    freeSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    freeSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 22);
    freeSlider.setTextValueSuffix (" Hz");
    addAndMakeVisible (freeSlider);
    freeAtt = std::make_unique<SA> (proc.apvts, "freefreq", freeSlider);

    for (auto* l : { &partialLabel, &freqLabel, &trackLabel })
    { l->setColour (juce::Label::textColourId, juce::Colours::white); addAndMakeVisible (l); }

    selectPartial (0);
    startTimerHz (15);
}

PartialAudioProcessorEditor::~PartialAudioProcessorEditor() = default;

void PartialAudioProcessorEditor::setView (int v)
{
    if (auto* p = proc.apvts.getParameter ("view")) p->setValueNotifyingHost (p->convertTo0to1 ((float) v));
}

void PartialAudioProcessorEditor::selectPartial (int i)
{
    selected = i;
    spectrum.selected = i;
    gainAtt.reset(); onAtt.reset(); killAtt.reset();
    gainAtt = std::make_unique<SA> (proc.apvts, partial::id (i, "gain"), gainSlider);
    onAtt   = std::make_unique<BA> (proc.apvts, partial::id (i, "on"), onButton);
    killAtt = std::make_unique<BA> (proc.apvts, partial::id (i, "kill"), killButton);
    partialLabel.setText (partial::label (i) + (partial::isHarmonic (i) ? "  (harmonique)" : "  (inharmonique)"), juce::dontSendNotification);
}

void PartialAudioProcessorEditor::timerCallback()
{
    const int view = (int) proc.apvts.getRawParameterValue ("view")->load();
    for (int i = 0; i < 3; ++i) viewButtons[i].setToggleState (i == view, juce::dontSendNotification);
    const float f0 = proc.displayF0.load();
    freqLabel.setText (partial::label (selected) + " : " + juce::String (f0 * partial::ratio (selected), 1) + " Hz", juce::dontSendNotification);
    const bool free = (int) proc.apvts.getRawParameterValue ("mode")->load() == 2;
    trackLabel.setText (free ? "FREE : racine manuelle"
                             : "f0 " + juce::String (f0, 1) + " Hz   confiance " + juce::String ((int) (proc.getConfidence() * 100)) + " %",
                        juce::dontSendNotification);
    freeSlider.setEnabled (free);
}

void PartialAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    g.setColour (kWhite); g.setFont (juce::FontOptions (20.f, juce::Font::bold));
    g.drawText ("PARTIAL", 16, 8, 140, 30, juce::Justification::left);
    g.setFont (11.f);
    g.setColour (kTurq);   g.drawText ("harmoniques", getWidth() - 330, 14, 90, 16, juce::Justification::left);
    g.setColour (kOrange); g.drawText ("inharmoniques", getWidth() - 240, 14, 90, 16, juce::Justification::left);
    g.setColour (kViolet); g.drawText ("traitement", getWidth() - 140, 14, 80, 16, juce::Justification::left);
}

void PartialAudioProcessorEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (34);
    top.removeFromLeft (140);
    for (auto& b : viewButtons) { b.setBounds (top.removeFromLeft (100).reduced (2)); }
    top.removeFromLeft (10);
    modeBox.setBounds (top.removeFromLeft (80).reduced (2));
    timeResBox.setBounds (top.removeFromLeft (80).reduced (2));
    gainResBox.setBounds (top.removeFromLeft (80).reduced (2));
    scButton.setBounds (top.removeFromLeft (110).reduced (2));

    auto bottom = r.removeFromBottom (80);
    spectrum.setBounds (r.reduced (0, 6));

    auto row1 = bottom.removeFromTop (36);
    partialLabel.setBounds (row1.removeFromLeft (180));
    freqLabel.setBounds (row1.removeFromLeft (150));
    onButton.setBounds (row1.removeFromLeft (70));
    killButton.setBounds (row1.removeFromLeft (70));
    gainSlider.setBounds (row1.reduced (4, 4));
    auto row2 = bottom.removeFromTop (36);
    trackLabel.setBounds (row2.removeFromLeft (330));
    freeSlider.setBounds (row2.reduced (4, 4));
}
