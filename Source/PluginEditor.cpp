#include "PluginEditor.h"

void GE7LookAndFeel::drawLinearSlider (juce::Graphics& g,
                                       int x, int y, int width, int height,
                                       float sliderPos,
                                       float minSliderPos,
                                       float maxSliderPos,
                                       const juce::Slider::SliderStyle style,
                                       juce::Slider& slider)
{
    juce::ignoreUnused (minSliderPos, maxSliderPos, style, slider);

    const float cx = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
    const float trackTop = static_cast<float> (y) + 8.0f;
    const float trackBottom = static_cast<float> (y + height) - 8.0f;

    // Recessed vertical fader slot
    g.setColour (juce::Colour (0xff0b0c0e));
    g.fillRoundedRectangle (cx - 3.0f, trackTop, 6.0f, trackBottom - trackTop, 2.5f);

    g.setColour (juce::Colour (0xff2e3238));
    g.drawRoundedRectangle (cx - 3.0f, trackTop, 6.0f, trackBottom - trackTop, 2.5f, 1.0f);

    // Center detent tick (0 dB)
    const float midY = (trackTop + trackBottom) * 0.5f;
    g.setColour (juce::Colour (0xffb0b5be));
    g.drawLine (cx - 12.0f, midY, cx - 5.0f, midY, 1.2f);
    g.drawLine (cx + 5.0f, midY, cx + 12.0f, midY, 1.2f);

    // Boss GE-7 molded black slider cap
    const float capW = 24.0f;
    const float capH = 16.0f;
    const float capX = cx - capW * 0.5f;
    const float capY = juce::jlimit (trackTop - 2.0f, trackBottom - capH + 2.0f, sliderPos - capH * 0.5f);

    // Drop shadow
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (capX + 1.5f, capY + 2.5f, capW, capH, 2.5f);

    // Cap body gradient
    juce::ColourGradient capGrad (juce::Colour (0xff3a3d42), capX, capY,
                                  juce::Colour (0xff17191c), capX, capY + capH, false);
    g.setGradientFill (capGrad);
    g.fillRoundedRectangle (capX, capY, capW, capH, 2.5f);

    g.setColour (juce::Colour (0xff565b63));
    g.drawRoundedRectangle (capX, capY, capW, capH, 2.5f, 1.0f);

    // Crisp white center indicator line on the cap
    g.setColour (juce::Colour (0xfff4f1e6));
    g.fillRect (capX + 2.0f, capY + capH * 0.5f - 1.1f, capW - 4.0f, 2.2f);
}

BarloGE7ProAudioProcessorEditor::BarloGE7ProAudioProcessorEditor (BarloGE7ProAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&lnf);
    setSize (470, 560);

    auto& apvts = audioProcessor.getAPVTS();

    for (int i = 0; i < BarloGE7ProAudioProcessor::kNumBands; ++i)
    {
        auto& s = bandSliders[static_cast<size_t> (i)];
        configureFader (s);
        addAndMakeVisible (s);
        bandAttachments[static_cast<size_t> (i)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
                apvts, BarloGE7ProAudioProcessor::kBandParamIDs[static_cast<size_t> (i)], s);
    }

    configureFader (levelSlider);
    addAndMakeVisible (levelSlider);
    levelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, "level", levelSlider);

    // Pro 18V / Vintage 9V toggle
    modeButton.setClickingTogglesState (true);
    modeButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff36393f));
    modeButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff1b5e91));
    modeButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffdcd8cc));
    modeButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    modeButton.onClick = [this]()
    {
        const bool isPro = modeButton.getToggleState();
        modeButton.setButtonText (isPro ? "PRO 18V" : "VINT 9V");
        if (auto* param = audioProcessor.getAPVTS().getParameter ("proMode"))
            param->setValueNotifyingHost (isPro ? 1.0f : 0.0f);
    };
    const bool initPro = (apvts.getRawParameterValue ("proMode")->load() > 0.5f);
    modeButton.setToggleState (initPro, juce::dontSendNotification);
    modeButton.setButtonText (initPro ? "PRO 18V" : "VINT 9V");
    addAndMakeVisible (modeButton);

    // Flat reset button
    flatButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff36393f));
    flatButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffdcd8cc));
    flatButton.onClick = [this]() { resetAllBandsFlat(); };
    addAndMakeVisible (flatButton);

    startTimerHz (24);
}

BarloGE7ProAudioProcessorEditor::~BarloGE7ProAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BarloGE7ProAudioProcessorEditor::configureFader (juce::Slider& slider)
{
    slider.setSliderStyle (juce::Slider::LinearVertical);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setDoubleClickReturnValue (true, 0.0);
    slider.setPopupDisplayEnabled (true, true, this);
    slider.setTextValueSuffix (" dB");
    slider.setVelocityBasedMode (false);
}

void BarloGE7ProAudioProcessorEditor::resetAllBandsFlat()
{
    auto& apvts = audioProcessor.getAPVTS();
    for (int i = 0; i < BarloGE7ProAudioProcessor::kNumBands; ++i)
    {
        if (auto* p = apvts.getParameter (BarloGE7ProAudioProcessor::kBandParamIDs[static_cast<size_t> (i)]))
            p->setValueNotifyingHost (p->convertTo0to1 (0.0f));
    }
    if (auto* lvl = apvts.getParameter ("level"))
        lvl->setValueNotifyingHost (lvl->convertTo0to1 (0.0f));
}

void BarloGE7ProAudioProcessorEditor::timerCallback()
{
    auto& apvts = audioProcessor.getAPVTS();
    const bool nowActive = (apvts.getRawParameterValue ("active")->load() > 0.5f);
    const bool nowPro    = (apvts.getRawParameterValue ("proMode")->load() > 0.5f);

    if (nowPro != modeButton.getToggleState())
    {
        modeButton.setToggleState (nowPro, juce::dontSendNotification);
        modeButton.setButtonText (nowPro ? "PRO 18V" : "VINT 9V");
    }

    if (nowActive != ledActive)
    {
        ledActive = nowActive;
        repaint();
    }
}

void BarloGE7ProAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (stompPadBounds.contains (e.getPosition()))
    {
        if (auto* param = audioProcessor.getAPVTS().getParameter ("active"))
        {
            const bool nextState = ! (audioProcessor.getAPVTS().getRawParameterValue ("active")->load() > 0.5f);
            param->setValueNotifyingHost (nextState ? 1.0f : 0.0f);
            ledActive = nextState;
            repaint();
        }
    }
}

void BarloGE7ProAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Classic Boss GE-7 cream/off-white pedal chassis
    juce::ColourGradient chassisGrad (juce::Colour (0xfff0ead8), 0.0f, 0.0f,
                                      juce::Colour (0xffddd5be), 0.0f, static_cast<float> (getHeight()), false);
    g.setGradientFill (chassisGrad);
    g.fillAll();

    // Subtle chassis outer bezel
    g.setColour (juce::Colour (0xffb5ad96));
    g.drawRoundedRectangle (6.0f, 6.0f,
                            static_cast<float> (getWidth() - 12),
                            static_cast<float> (getHeight() - 12), 14.0f, 2.0f);

    // Top dark faceplate strip
    const auto headerArea = juce::Rectangle<float> (18.0f, 16.0f, static_cast<float> (getWidth() - 36), 44.0f);
    g.setColour (juce::Colour (0xff1d2024));
    g.fillRoundedRectangle (headerArea, 6.0f);

    g.setColour (juce::Colour (0xfff4f1e6));
    g.setFont (juce::Font (juce::FontOptions (17.0f, juce::Font::bold)));
    g.drawText ("DR. BARLO  GE-7 PRO", headerArea.reduced (14.0f, 0.0f), juce::Justification::centredLeft);

    // Analog.Man Pro Mod bright blue LED in header center
    const float ledX = static_cast<float> (getWidth()) * 0.5f + 16.0f;
    const float ledY = headerArea.getCentreY();

    if (ledActive)
    {
        juce::ColourGradient glow (juce::Colour (0xff38b6ff).withAlpha (0.65f), ledX, ledY,
                                   juce::Colour (0xff38b6ff).withAlpha (0.0f), ledX + 16.0f, ledY, true);
        g.setGradientFill (glow);
        g.fillEllipse (ledX - 16.0f, ledY - 16.0f, 32.0f, 32.0f);
    }

    g.setColour (juce::Colour (0xff0c0d0f));
    g.fillEllipse (ledX - 7.0f, ledY - 7.0f, 14.0f, 14.0f);
    g.setColour (ledActive ? juce::Colour (0xff56ccff) : juce::Colour (0xff1f3444));
    g.fillEllipse (ledX - 5.0f, ledY - 5.0f, 10.0f, 10.0f);
    if (ledActive)
    {
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillEllipse (ledX - 2.2f, ledY - 3.0f, 3.2f, 3.2f);
    }

    // Recessed dark charcoal EQ panel
    const auto eqPanel = juce::Rectangle<float> (18.0f, 72.0f, static_cast<float> (getWidth() - 36), 278.0f);
    g.setColour (juce::Colour (0xff1c1e22));
    g.fillRoundedRectangle (eqPanel, 8.0f);
    g.setColour (juce::Colour (0xff3b3f47));
    g.drawRoundedRectangle (eqPanel, 8.0f, 1.5f);

    // dB scale lines inside EQ panel
    const float sliderTop = 104.0f;
    const float sliderBottom = 304.0f;
    const float scaleXLeft = 56.0f;
    const float scaleXRight = static_cast<float> (getWidth() - 28);

    const std::array<int, 7> dbMarks = { 15, 10, 5, 0, -5, -10, -15 };
    g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));

    for (size_t i = 0; i < dbMarks.size(); ++i)
    {
        const float frac = static_cast<float> (i) / static_cast<float> (dbMarks.size() - 1);
        const float yPos = sliderTop + 8.0f + frac * ((sliderBottom - sliderTop) - 16.0f);
        const bool isZero = (dbMarks[i] == 0);

        g.setColour (isZero ? juce::Colour (0xff7d838e) : juce::Colour (0xff33373f));
        g.drawHorizontalLine (static_cast<int> (std::round (yPos)), scaleXLeft, scaleXRight);

        g.setColour (isZero ? juce::Colour (0xfff4f1e6) : juce::Colour (0xff9da3ae));
        const juce::String txt = (dbMarks[i] > 0 ? "+" : "") + juce::String (dbMarks[i]);
        g.drawText (txt, 22, static_cast<int> (yPos) - 7, 30, 14, juce::Justification::centredRight);
    }

    // Vertical divider separating 7 EQ bands from Level slider
    const float dividerX = static_cast<float> (levelSlider.getX()) - 7.0f;
    g.setColour (juce::Colour (0xff4c515c));
    g.drawVerticalLine (static_cast<int> (std::round (dividerX)), eqPanel.getY() + 14.0f, eqPanel.getBottom() - 14.0f);

    // Frequency labels below faders
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.setColour (juce::Colour (0xfff4f1e6));

    for (int i = 0; i < BarloGE7ProAudioProcessor::kNumBands; ++i)
    {
        const auto& s = bandSliders[static_cast<size_t> (i)];
        g.drawText (BarloGE7ProAudioProcessor::kBandLabels[static_cast<size_t> (i)],
                    s.getX() - 4, 314, s.getWidth() + 8, 20, juce::Justification::centred);
    }

    g.setColour (juce::Colour (0xff56ccff));
    g.drawText ("LEVEL", levelSlider.getX() - 6, 314, levelSlider.getWidth() + 12, 20, juce::Justification::centred);

    // Subtitle on cream body
    g.setColour (juce::Colour (0xff34373c));
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    g.drawText ("EQUALIZER   •   GYRATOR CIRCUIT   •   OPA2134 PRO MOD",
                18, 360, getWidth() - 36, 22, juce::Justification::centred);

    // Classic Boss rubber stomp switch pad
    const auto pad = stompPadBounds.toFloat();
    g.setColour (juce::Colour (0xff15171a));
    g.fillRoundedRectangle (pad, 12.0f);
    g.setColour (juce::Colour (0xff3b3e45));
    g.drawRoundedRectangle (pad, 12.0f, 2.0f);

    // Rubber pad grip lines
    g.setColour (juce::Colour (0xff23262b));
    for (float yLine = pad.getY() + 18.0f; yLine < pad.getY() + 62.0f; yLine += 8.0f)
        g.fillRoundedRectangle (pad.getX() + 26.0f, yLine, pad.getWidth() - 52.0f, 3.0f, 1.5f);

    // Emblem plate inside stomp pad
    const auto badge = juce::Rectangle<float> (pad.getX() + 26.0f, pad.getBottom() - 68.0f, pad.getWidth() - 52.0f, 48.0f);
    g.setColour (juce::Colour (0xff24272d));
    g.fillRoundedRectangle (badge, 6.0f);
    g.setColour (juce::Colour (0xff525760));
    g.drawRoundedRectangle (badge, 6.0f, 1.0f);

    g.setColour (ledActive ? juce::Colour (0xfff4f1e6) : juce::Colour (0xff7d838e));
    g.setFont (juce::Font (juce::FontOptions (16.0f, juce::Font::bold)));
    g.drawText (ledActive ? "ACTIVE  (CLICK TO BYPASS)" : "BYPASSED  (CLICK TO ENGAGE)",
                badge.toNearestInt(), juce::Justification::centred);
}

void BarloGE7ProAudioProcessorEditor::resized()
{
    modeButton.setBounds (getWidth() - 166, 25, 76, 26);
    flatButton.setBounds (getWidth() - 82, 25, 56, 26);

    const int startX = 60;
    const int sliderY = 104;
    const int sliderH = 200;
    const int bandW = 44;

    for (int i = 0; i < BarloGE7ProAudioProcessor::kNumBands; ++i)
        bandSliders[static_cast<size_t> (i)].setBounds (startX + i * bandW, sliderY, bandW, sliderH);

    levelSlider.setBounds (startX + BarloGE7ProAudioProcessor::kNumBands * bandW + 18,
                           sliderY, 48, sliderH);

    stompPadBounds = juce::Rectangle<int> (28, 392, getWidth() - 56, 144);
}
