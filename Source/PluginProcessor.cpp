#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

// ===========================================================================
// MiniFx 1.2: Delay -> Reverb (with Low Cut / Hi Cut) -> Output gain
// Rotary-knob interface, live 3D wave visualizer, user presets, 18 skins.
// With default settings the plugin is fully transparent (no level change).
// ===========================================================================

namespace
{
    // -----------------------------------------------------------------------
    // Skins (colour themes). Add your own by adding one more line here.
    // order: name, window, panel, knob track, value arc, knob body, pointer, text,
    //        wave colour for low frequencies, wave colour for high frequencies
    // -----------------------------------------------------------------------
    struct Skin
    {
        const char* name;
        juce::uint32 bg, panel, track, arc, body, pointer, text, vizLo, vizHi;
    };

    const std::vector<Skin>& allSkins()
    {
        static const std::vector<Skin> skins = {
            { "Valhalla Red",  0xffb3171f, 0xff8f1018, 0xff5a0a10, 0xfff7f1ec, 0xfff7f1ec, 0xffb3171f, 0xfff7f1ec, 0xffff5a4d, 0xffb57cff },
            { "Midnight Blue", 0xff101a2e, 0xff0b1322, 0xff22314f, 0xff4aa3ff, 0xffe8f0ff, 0xff101a2e, 0xffe8f0ff, 0xffff4d5e, 0xff7dffb2 },
            { "Emerald",       0xff0f4d3a, 0xff0a3a2b, 0xff072a1f, 0xff7dffc4, 0xffe9fff5, 0xff0f4d3a, 0xffe9fff5, 0xffff5a5a, 0xffc28bff },
            { "Amber Tape",    0xff3a2a14, 0xff2b1e0e, 0xff1a1208, 0xffffb02e, 0xfff3e3c3, 0xff3a2a14, 0xfff3e3c3, 0xffff4a2e, 0xff9be36b },
            { "Violet Neon",   0xff1c1033, 0xff140a26, 0xff2d1b52, 0xffff4fd8, 0xfff1e8ff, 0xff1c1033, 0xfff1e8ff, 0xffff3d6e, 0xff5cffc8 },
            { "Graphite",      0xff2b2b2e, 0xff1f1f21, 0xff3a3a3e, 0xffe0e0e0, 0xffd0d0d4, 0xff2b2b2e, 0xffeeeeee, 0xffff5252, 0xffb388ff },
            { "Ice White",     0xffe9eef3, 0xffd6dde5, 0xffb8c3cf, 0xff1d6fd1, 0xffffffff, 0xff1d6fd1, 0xff1c2733, 0xffe53935, 0xff7c4dff },
            { "Sunset",        0xff3b1230, 0xff2b0d23, 0xff561b47, 0xffff8a3d, 0xffffe9d6, 0xff3b1230, 0xffffe9d6, 0xffff4d3d, 0xffc77dff },
            { "Ocean",         0xff0b3c5d, 0xff082b44, 0xff05202f, 0xff3ee0d0, 0xffe6fbff, 0xff0b3c5d, 0xffe6fbff, 0xffff5a5a, 0xff9b7bff },
            { "Crimson Night", 0xff12080a, 0xff1d0c0f, 0xff2e1216, 0xffff2d3f, 0xfff2e6e6, 0xff12080a, 0xfff2e6e6, 0xffff2d3f, 0xff9d6bff },
            { "Mint Cream",    0xffe3f4ec, 0xffcfe9dc, 0xffa9d3bf, 0xff1c9c6b, 0xffffffff, 0xff1c9c6b, 0xff15382b, 0xffe0443e, 0xff7a4bd6 },
            { "Rose Gold",     0xff4a2a30, 0xff3a2025, 0xff2a171b, 0xfff2b8a0, 0xfff8e1d6, 0xff4a2a30, 0xfff8e1d6, 0xffff5d6c, 0xffc8a0ff },
            { "Mono Light",    0xfff2f2f2, 0xffe0e0e0, 0xffc9c9c9, 0xff222222, 0xffffffff, 0xff222222, 0xff1a1a1a, 0xffd32f2f, 0xff6a3de8 },
            { "Cyber Yellow",  0xff141414, 0xff0c0c0c, 0xff2a2a2a, 0xffffe600, 0xfff5f0c0, 0xff141414, 0xfffff8c2, 0xffff3b3b, 0xff7dffb2 },
            { "Lavender",      0xffdcd3f2, 0xffc9bde8, 0xffaea0d9, 0xff6a4bd1, 0xffffffff, 0xff6a4bd1, 0xff2a1f4d, 0xffe0414e, 0xff2fa36b },
            { "Forest",        0xff1f3a2a, 0xff15291d, 0xff0d1c13, 0xff9be37a, 0xffe8f5df, 0xff1f3a2a, 0xffe8f5df, 0xffff5a4d, 0xffd38bff },
            { "Coral Reef",    0xff0e4d5c, 0xff0a3a46, 0xff062a33, 0xffff7a6b, 0xfffff1ea, 0xff0e4d5c, 0xfffff1ea, 0xffff5252, 0xff9a8bff },
            { "Deep Space",    0xff0a0b18, 0xff12142a, 0xff1b1e3d, 0xff8f9bff, 0xffe8eaff, 0xff0a0b18, 0xffe8eaff, 0xffff4d6d, 0xff5cf2d6 }
        };
        return skins;
    }
}

// ===========================================================================
// Audio processor
// ===========================================================================
class MiniFx : public juce::AudioProcessor
{
public:
    MiniFx()
        : AudioProcessor(BusesProperties()
                             .withInput("Input", juce::AudioChannelSet::stereo(), true)
                             .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          apvts(*this, nullptr, "STATE", createLayout())
    {
        for (auto& v : scopeBuf)
            v.store(0.0f);
    }

    const juce::String getName() const override { return "MiniFx"; }

    void prepareToPlay(double sr, int blockSize) override
    {
        sampleRate = sr;
        const int maxBlock = juce::jmax(1, blockSize);
        juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, 2 };

        delay.prepare(spec);
        delay.reset();
        reverb.prepare(spec);
        reverb.reset();
        wetBuffer.setSize(2, maxBlock);

        for (auto* f : { &echoHp, &revHp })
        {
            f->prepare(spec);
            f->setType(juce::dsp::StateVariableTPTFilterType::highpass);
            f->reset();
        }
        for (auto* f : { &echoLp, &revLp })
        {
            f->prepare(spec);
            f->setType(juce::dsp::StateVariableTPTFilterType::lowpass);
            f->reset();
        }

        smFeedback.reset(sr, 0.03);     smFeedback.setCurrentAndTargetValue(get("delay_fb"));
        smDelayMix.reset(sr, 0.03);     smDelayMix.setCurrentAndTargetValue(get("delay_mix"));
        smRevMix.reset(sr, 0.03);       smRevMix.setCurrentAndTargetValue(get("rev_mix"));
        smDelaySamples.reset(sr, 0.05); smDelaySamples.setCurrentAndTargetValue(delayInSamples());
        lastOutGain = juce::Decibels::decibelsToGain(get("out_db"));
    }

    void releaseResources() override {}

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override
    {
        return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
            && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;

        const int numCh = juce::jmin(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (numCh == 0 || numSamples == 0)
            return;

        smFeedback.setTargetValue(get("delay_fb"));
        smDelayMix.setTargetValue(get("delay_mix"));
        smDelaySamples.setTargetValue(delayInSamples());
        smRevMix.setTargetValue(get("rev_mix"));

        // Low Cut / Hi Cut act on the effect signal (echoes and reverb), the dry signal stays untouched
        const float lowCut = juce::jlimit(10.0f, 2000.0f, get("low_cut"));
        const float hiCut  = juce::jlimit(500.0f, (float) (0.45 * sampleRate), get("hi_cut"));
        echoHp.setCutoffFrequency(lowCut);
        revHp.setCutoffFrequency(lowCut);
        echoLp.setCutoffFrequency(hiCut);
        revLp.setCutoffFrequency(hiCut);

        // ---- delay with feedback (per sample) ----
        for (int i = 0; i < numSamples; ++i)
        {
            const float fb     = smFeedback.getNextValue();
            const float delMix = smDelayMix.getNextValue();
            const float dSamp  = smDelaySamples.getNextValue();

            for (int ch = 0; ch < numCh; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                const float dry = data[i];

                float echo = delay.popSample(ch, dSamp);
                echo = echoLp.processSample(ch, echoHp.processSample(ch, echo));
                delay.pushSample(ch, dry + echo * fb);

                data[i] = dry + echo * delMix;
            }
        }

        // ---- reverb: wet-only copy, filtered, mixed back by hand (mix 0 = untouched signal) ----
        juce::dsp::Reverb::Parameters rp;
        rp.roomSize = get("rev_size");
        rp.damping  = get("rev_damp");
        rp.wetLevel = 0.33f;
        rp.dryLevel = 0.0f;
        rp.width    = 1.0f;
        reverb.setParameters(rp);

        wetBuffer.setSize(numCh, numSamples, false, false, true);
        for (int ch = 0; ch < numCh; ++ch)
            wetBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

        {
            juce::dsp::AudioBlock<float> wetBlock(wetBuffer);
            juce::dsp::ProcessContextReplacing<float> ctx(wetBlock);
            reverb.process(ctx);
        }

        for (int i = 0; i < numSamples; ++i)
        {
            const float m = smRevMix.getNextValue();
            for (int ch = 0; ch < numCh; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                float wet = wetBuffer.getSample(ch, i);
                wet = revLp.processSample(ch, revHp.processSample(ch, wet));
                data[i] = data[i] * (1.0f - m) + wet * m;
            }
        }

        // ---- output gain, ramped to avoid clicks ----
        const float outGain = juce::Decibels::decibelsToGain(get("out_db"));
        buffer.applyGainRamp(0, numSamples, lastOutGain, outGain);
        lastOutGain = outGain;

        pushToScope(buffer, numCh, numSamples);
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& dest) override
    {
        auto state = apvts.copyState();
        state.setProperty("skin", skinIndex.load(), nullptr);
        if (auto xml = state.createXml())
            copyXmlToBinary(*xml, dest);
    }

    void setStateInformation(const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary(data, size))
        {
            if (xml->hasTagName(apvts.state.getType()))
            {
                apvts.replaceState(juce::ValueTree::fromXml(*xml));
                skinIndex = (int) apvts.state.getProperty("skin", 0);
            }
        }
    }

    // ---- used by the editor ----
    juce::AudioProcessorValueTreeState& getState() { return apvts; }
    int getSkin() const { return skinIndex.load(); }
    void setSkin(int index) { skinIndex = index; }

    // copies the most recent `count` output samples (mono mix) for the visualizer
    void readScope(float* dest, int count) const
    {
        const int w = scopeWrite.load(std::memory_order_acquire);
        for (int k = 0; k < count; ++k)
            dest[k] = scopeBuf[(size_t) ((w - count + k) & (scopeSize - 1))].load(std::memory_order_relaxed);
    }

private:
    static constexpr int scopeSize = 4096;   // power of two

    void pushToScope(const juce::AudioBuffer<float>& buffer, int numCh, int numSamples)
    {
        int w = scopeWrite.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            float m = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
                m += buffer.getReadPointer(ch)[i];
            scopeBuf[(size_t) w].store(m / (float) numCh, std::memory_order_relaxed);
            w = (w + 1) & (scopeSize - 1);
        }
        scopeWrite.store(w, std::memory_order_release);
    }

    float get(const char* id) const { return apvts.getRawParameterValue(id)->load(); }

    float delayInSamples() const
    {
        return juce::jlimit(1.0f, 380000.0f, get("delay_ms") * 0.001f * (float) sampleRate);
    }

    enum class Unit { percent, ms, db, hz };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;

        auto add = [&l](const char* id, const char* name, juce::NormalisableRange<float> range, float def, Unit unit)
        {
            auto attributes = juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction([unit](float v, int) -> juce::String
                {
                    if (unit == Unit::percent) return juce::String(juce::roundToInt(v * 100.0f)) + " %";
                    if (unit == Unit::ms)      return juce::String(juce::roundToInt(v)) + " ms";
                    if (unit == Unit::hz)
                        return v >= 1000.0f ? juce::String(v / 1000.0f, 1) + " kHz"
                                            : juce::String(juce::roundToInt(v)) + " Hz";
                    return juce::String(v, 1) + " dB";
                })
                .withValueFromStringFunction([unit](const juce::String& text) -> float
                {
                    float x = text.retainCharacters("-0123456789.").getFloatValue();
                    if (unit == Unit::hz && text.containsIgnoreCase("k"))
                        x *= 1000.0f;
                    return unit == Unit::percent ? x / 100.0f : x;
                });

            l.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ id, 1 }, name, range, def, attributes));
        };

        using R = juce::NormalisableRange<float>;

        juce::NormalisableRange<float> lowCutRange(20.0f, 1000.0f);
        lowCutRange.setSkewForCentre(150.0f);
        juce::NormalisableRange<float> hiCutRange(1000.0f, 20000.0f);
        hiCutRange.setSkewForCentre(5000.0f);

        // defaults are transparent: no delay, no reverb, filters fully open, 0 dB output
        add("delay_ms",  "Delay Time",     R(1.0f, 1000.0f),  350.0f,   Unit::ms);
        add("delay_fb",  "Delay Feedback", R(0.0f, 0.95f),    0.35f,    Unit::percent);
        add("delay_mix", "Delay Mix",      R(0.0f, 1.0f),     0.0f,     Unit::percent);
        add("rev_size",  "Reverb Size",    R(0.0f, 1.0f),     0.6f,     Unit::percent);
        add("rev_damp",  "Reverb Damping", R(0.0f, 1.0f),     0.5f,     Unit::percent);
        add("rev_mix",   "Reverb Mix",     R(0.0f, 1.0f),     0.0f,     Unit::percent);
        add("low_cut",   "Low Cut",        lowCutRange,       20.0f,    Unit::hz);
        add("hi_cut",    "Hi Cut",         hiCutRange,        20000.0f, Unit::hz);
        add("out_db",    "Output",         R(-24.0f, 12.0f),  0.0f,     Unit::db);
        return l;
    }

    juce::AudioProcessorValueTreeState apvts;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delay { 384000 };
    juce::dsp::Reverb reverb;
    juce::dsp::StateVariableTPTFilter<float> echoHp, echoLp, revHp, revLp;
    juce::AudioBuffer<float> wetBuffer;
    juce::SmoothedValue<float> smFeedback, smDelayMix, smRevMix, smDelaySamples;
    float lastOutGain = 1.0f;
    double sampleRate = 44100.0;
    std::atomic<int> skinIndex { 0 };

    std::array<std::atomic<float>, scopeSize> scopeBuf;
    std::atomic<int> scopeWrite { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MiniFx)
};

// ===========================================================================
// Look and feel: round knobs, skin colours, clean minimalist font
// ===========================================================================
namespace
{
    class KnobLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        KnobLookAndFeel() { setSkin(allSkins()[0]); }

        void setSkin(const Skin& s)
        {
            bg      = juce::Colour(s.bg);
            panel   = juce::Colour(s.panel);
            track   = juce::Colour(s.track);
            arc     = juce::Colour(s.arc);
            body    = juce::Colour(s.body);
            pointer = juce::Colour(s.pointer);
            text    = juce::Colour(s.text);
            vizLo   = juce::Colour(s.vizLo);
            vizHi   = juce::Colour(s.vizHi);

            setColour(juce::PopupMenu::backgroundColourId, panel);
            setColour(juce::PopupMenu::textColourId, text);
            setColour(juce::PopupMenu::highlightedBackgroundColourId, arc.withAlpha(0.35f));
            setColour(juce::PopupMenu::highlightedTextColourId, text);
        }

        // plain, straight sans-serif that ships with Windows
        juce::Font font(float h) const
        {
            return juce::Font(juce::FontOptions().withName(typefaceName).withHeight(h));
        }

        void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                              float startAngle, float endAngle, juce::Slider&) override
        {
            auto bounds = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(6.0f);
            const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
            const auto c = bounds.getCentre();
            const float angle = startAngle + pos * (endAngle - startAngle);
            const juce::PathStrokeType stroke(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

            juce::Path trackPath;
            trackPath.addCentredArc(c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
            g.setColour(track);
            g.strokePath(trackPath, stroke);

            if (pos > 0.0f)
            {
                juce::Path value;
                value.addCentredArc(c.x, c.y, r, r, 0.0f, startAngle, angle, true);
                g.setColour(arc);
                g.strokePath(value, stroke);
            }

            const float kr = r * 0.74f;
            g.setColour(body);
            g.fillEllipse(c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);

            juce::Path pointerPath;
            pointerPath.addRoundedRectangle(-1.75f, -kr + 4.0f, 3.5f, kr * 0.45f, 1.75f);
            g.setColour(pointer);
            g.fillPath(pointerPath, juce::AffineTransform::rotation(angle).translated(c.x, c.y));
        }

        juce::Font getLabelFont(juce::Label&) override { return font(14.0f); }
        juce::Font getComboBoxFont(juce::ComboBox&) override { return font(15.0f); }
        juce::Font getPopupMenuFont() override { return font(15.0f); }
        juce::Font getTextButtonFont(juce::TextButton&, int) override { return font(14.0f); }

        juce::Colour bg, panel, track, arc, body, pointer, text, vizLo, vizHi;
        juce::String typefaceName { "Segoe UI" };
    };

    // colour between two colours along the shortest way round the colour wheel
    // (red -> violet goes through pink, red -> green goes through yellow)
    juce::Colour mixColours(juce::Colour a, juce::Colour b, float t)
    {
        const float h0 = a.getHue(), h1 = b.getHue();
        float dh = h1 - h0;
        if (dh > 0.5f)  dh -= 1.0f;
        if (dh < -0.5f) dh += 1.0f;

        float h = h0 + dh * t;
        if (h < 0.0f)  h += 1.0f;
        if (h >= 1.0f) h -= 1.0f;

        const float s = a.getSaturation() + (b.getSaturation() - a.getSaturation()) * t;
        const float v = a.getBrightness() + (b.getBrightness() - a.getBrightness()) * t;
        return juce::Colour::fromHSV(h, s, v, 1.0f);
    }
}

// ===========================================================================
// 3D wave visualizer: stacked spectrum lines that scroll into the distance.
// Line colour: lots of bass = low colour (red), more highs = high colour
// (violet / green, depending on the skin). Low Cut / Hi Cut are shaded.
// ===========================================================================
class WaveView : public juce::Component, private juce::Timer
{
public:
    WaveView(MiniFx& p, KnobLookAndFeel& l)
        : proc(p), laf(l), fft(fftOrder),
          window((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false)
    {
        fftData.fill(0.0f);
        smooth.fill(0.0f);
        startTimerHz(30);
    }

    ~WaveView() override { stopTimer(); }

    void paint(juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();

        g.setColour(laf.track);
        g.fillRoundedRectangle(area, 10.0f);

        juce::Graphics::ScopedSaveState saveState(g);
        juce::Path clip;
        clip.addRoundedRectangle(area, 10.0f);
        g.reduceClipRegion(clip, juce::AffineTransform());

        const auto inner = area.reduced(12.0f, 10.0f);

        // oldest (back) first, newest (front) last, so the front hides what is behind it
        for (int k = numLines - 1; k >= 0; --k)
        {
            const auto& line = lines[(size_t) ((head + k) % numLines)];
            const float d = (float) k / (float) (numLines - 1);       // 0 = front, 1 = back

            const float baseY = inner.getBottom() - 4.0f - d * inner.getHeight() * 0.5f;
            const float w     = inner.getWidth() * (1.0f - 0.22f * d);
            const float left  = inner.getCentreX() - w * 0.5f;
            const float amp   = inner.getHeight() * 0.50f * (1.0f - 0.30f * d);

            juce::Path p;
            for (int b = 0; b < numBands; ++b)
            {
                const float x = left + w * (float) b / (float) (numBands - 1);
                const float y = baseY - line.level[(size_t) b] * amp;
                if (b == 0) p.startNewSubPath(x, y);
                else        p.lineTo(x, y);
            }

            juce::Path filled(p);
            filled.lineTo(left + w, area.getBottom());
            filled.lineTo(left, area.getBottom());
            filled.closeSubPath();

            g.setColour(laf.track);
            g.fillPath(filled);

            g.setColour(mixColours(laf.vizLo, laf.vizHi, line.t).withAlpha(1.0f - 0.65f * d));
            g.strokePath(p, juce::PathStrokeType(1.7f - 0.8f * d));
        }

        // Low Cut / Hi Cut: shade what the filters remove
        const float lowCut = proc.getState().getRawParameterValue("low_cut")->load();
        const float hiCut  = proc.getState().getRawParameterValue("hi_cut")->load();
        const float xLow = freqToX(lowCut, inner);
        const float xHi  = freqToX(hiCut, inner);

        if (xLow > inner.getX() + 1.0f)
        {
            g.setColour(laf.bg.withAlpha(0.5f));
            g.fillRect(juce::Rectangle<float>(inner.getX(), area.getY(), xLow - inner.getX(), area.getHeight()));
            g.setColour(laf.text.withAlpha(0.6f));
            g.drawLine(xLow, area.getY() + 6.0f, xLow, area.getBottom() - 6.0f, 1.0f);
        }
        if (xHi < inner.getRight() - 1.0f)
        {
            g.setColour(laf.bg.withAlpha(0.5f));
            g.fillRect(juce::Rectangle<float>(xHi, area.getY(), inner.getRight() - xHi, area.getHeight()));
            g.setColour(laf.text.withAlpha(0.6f));
            g.drawLine(xHi, area.getY() + 6.0f, xHi, area.getBottom() - 6.0f, 1.0f);
        }

        g.setColour(laf.text.withAlpha(0.45f));
        g.setFont(laf.font(11.0f));
        g.drawText("30 Hz", juce::Rectangle<float>(inner.getX(), area.getY() + 2.0f, 60.0f, 14.0f),
                   juce::Justification::centredLeft);
        g.drawText("18 kHz", juce::Rectangle<float>(inner.getRight() - 60.0f, area.getY() + 2.0f, 60.0f, 14.0f),
                   juce::Justification::centredRight);
    }

private:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize  = 1 << fftOrder;   // 2048
    static constexpr int numBands = 64;
    static constexpr int numLines = 22;
    static constexpr float viewMin = 30.0f;
    static constexpr float viewMax = 18000.0f;

    struct Line
    {
        std::array<float, numBands> level {};
        float t = 0.0f;                              // 0 = bassy, 1 = bright
    };

    static float freqToX(float freq, const juce::Rectangle<float>& inner)
    {
        const float pos = std::log(freq / viewMin) / std::log(viewMax / viewMin);
        return inner.getX() + inner.getWidth() * juce::jlimit(0.0f, 1.0f, pos);
    }

    void timerCallback() override
    {
        fftData.fill(0.0f);
        proc.readScope(fftData.data(), fftSize);
        window.multiplyWithWindowingTable(fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform(fftData.data());

        double sr = proc.getSampleRate();
        if (sr < 8000.0)
            sr = 44100.0;

        float total = 0.0f, weighted = 0.0f;

        for (int b = 0; b < numBands; ++b)
        {
            const float f0 = viewMin * std::pow(viewMax / viewMin, (float) b / (float) numBands);
            const float f1 = viewMin * std::pow(viewMax / viewMin, (float) (b + 1) / (float) numBands);

            const int i0 = juce::jlimit(1, fftSize / 2 - 1, (int) std::floor(f0 * (float) fftSize / (float) sr));
            const int i1 = juce::jlimit(i0, fftSize / 2 - 1, (int) std::ceil(f1 * (float) fftSize / (float) sr));

            float m = 0.0f;
            for (int i = i0; i <= i1; ++i)
                m = juce::jmax(m, fftData[(size_t) i]);

            // a full-scale sine gives a magnitude of fftSize / 4 with a Hann window
            const float amp = m / ((float) fftSize * 0.25f);
            const float fc  = std::sqrt(f0 * f1);
            const float tilt = 2.5f * juce::jmax(0.0f, std::log2(fc / 500.0f));   // highs are quieter in music
            const float db = juce::Decibels::gainToDecibels(amp, -100.0f) + tilt;
            const float norm = juce::jlimit(0.0f, 1.0f, (db + 75.0f) / 70.0f);

            smooth[(size_t) b] = norm > smooth[(size_t) b] ? norm : smooth[(size_t) b] * 0.82f + norm * 0.18f;

            const float e = norm * norm;
            total += e;
            weighted += e * ((float) b / (float) (numBands - 1));
        }

        // where is the energy: low bands -> 0 (red), high bands -> 1 (violet / green)
        if (total > 0.05f)
        {
            const float centroid = weighted / total;
            const float target = juce::jlimit(0.0f, 1.0f, (centroid - 0.25f) / 0.4f);
            tSmooth += (target - tSmooth) * 0.15f;
        }

        head = (head + numLines - 1) % numLines;
        auto& line = lines[(size_t) head];
        line.level = smooth;
        line.t = tSmooth;

        repaint();
    }

    MiniFx& proc;
    KnobLookAndFeel& laf;
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::array<float, 2 * fftSize> fftData {};
    std::array<float, numBands> smooth {};
    std::array<Line, numLines> lines {};
    int head = 0;
    float tSmooth = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaveView)
};

// ===========================================================================
// Editor
// ===========================================================================
class MiniFxEditor : public juce::AudioProcessorEditor
{
public:
    explicit MiniFxEditor(MiniFx& p) : AudioProcessorEditor(&p), proc(p), wave(p, laf)
    {
        setSize(900, 400);

        beginSection("DELAY");
        addKnob("delay_ms",  "TIME");
        addKnob("delay_fb",  "FEEDBACK");
        addKnob("delay_mix", "MIX");

        beginSection("REVERB");
        addKnob("rev_size",  "SIZE");
        addKnob("rev_damp",  "DAMPING");
        addKnob("rev_mix",   "MIX");

        beginSection("FILTER");
        addKnob("low_cut",   "LOW CUT");
        addKnob("hi_cut",    "HI CUT");

        beginSection("OUTPUT");
        addKnob("out_db",    "GAIN");

        addAndMakeVisible(wave);

        // skin selector
        for (size_t i = 0; i < allSkins().size(); ++i)
            skinBox.addItem(allSkins()[i].name, (int) i + 1);
        skinBox.setLookAndFeel(&laf);
        addAndMakeVisible(skinBox);

        // preset selector (editable: type a name, press SAVE)
        presetBox.setEditableText(true);
        presetBox.setJustificationType(juce::Justification::centredLeft);
        presetBox.setLookAndFeel(&laf);
        addAndMakeVisible(presetBox);
        refreshPresetList();
        presetBox.setText("Init", juce::dontSendNotification);
        presetBox.onChange = [this]
        {
            const int id = presetBox.getSelectedId();
            if (id >= 1000 && (id - 1000) < userFiles.size())
                loadUserPreset(userFiles[id - 1000]);
            else if (id > 0)
                applyFactory(id - 1);
        };

        saveButton.onClick   = [this] { saveCurrentPreset(); };
        deleteButton.onClick = [this] { deleteCurrentPreset(); };
        saveButton.setLookAndFeel(&laf);
        deleteButton.setLookAndFeel(&laf);
        addAndMakeVisible(saveButton);
        addAndMakeVisible(deleteButton);

        applySkin(proc.getSkin());
        skinBox.onChange = [this] { applySkin(skinBox.getSelectedId() - 1); };

        resized();
    }

    ~MiniFxEditor() override
    {
        for (auto& k : knobs)
            k->slider.setLookAndFeel(nullptr);
        skinBox.setLookAndFeel(nullptr);
        presetBox.setLookAndFeel(nullptr);
        saveButton.setLookAndFeel(nullptr);
        deleteButton.setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(laf.bg);

        g.setColour(laf.text);
        g.setFont(laf.font(30.0f));
        g.drawText("MINIFX", 24, 10, 170, 48, juce::Justification::centredLeft);

        g.setColour(laf.text.withAlpha(0.35f));
        g.drawHorizontalLine(64, 16.0f, (float) getWidth() - 16.0f);

        for (auto& s : sections)
        {
            g.setColour(laf.panel);
            g.fillRoundedRectangle(s.bounds.toFloat(), 10.0f);
            g.setColour(laf.text);
            g.setFont(laf.font(15.0f));
            g.drawText(s.title, s.bounds.withHeight(34), juce::Justification::centred);
        }
    }

    void resized() override
    {
        // top bar: skin | preset | SAVE | DELETE
        juce::Rectangle<int> bar(getWidth() - 16 - 502, 18, 502, 32);
        deleteButton.setBounds(bar.removeFromRight(74));
        bar.removeFromRight(8);
        saveButton.setBounds(bar.removeFromRight(74));
        bar.removeFromRight(8);
        skinBox.setBounds(bar.removeFromLeft(130));
        bar.removeFromLeft(8);
        presetBox.setBounds(bar);

        auto area = getLocalBounds().reduced(16, 0);
        area.removeFromTop(72);
        wave.setBounds(area.removeFromTop(130));
        area.removeFromTop(10);
        area.removeFromBottom(16);

        if (knobs.empty())
            return;

        const int pad = 8, gap = 10, titleH = 34;
        const int nSec = (int) sections.size();
        const int cellW = (area.getWidth() - gap * (nSec - 1) - pad * 2 * nSec) / (int) knobs.size();

        int x = area.getX();
        for (auto& s : sections)
        {
            const int w = s.count * cellW + pad * 2;
            s.bounds = { x, area.getY(), w, area.getHeight() };

            auto inner = s.bounds.reduced(pad, 0).withTrimmedTop(titleH);
            for (int i = 0; i < s.count; ++i)
            {
                auto cell = inner.removeFromLeft(cellW);
                auto& k = *knobs[(size_t) (s.firstKnob + i)];
                k.caption.setBounds(cell.removeFromTop(20));
                k.slider.setBounds(cell);
            }
            x += w + gap;
        }
        repaint();
    }

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label caption;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct Section
    {
        juce::String title;
        int firstKnob = 0;
        int count = 0;
        juce::Rectangle<int> bounds;
    };

    void beginSection(const juce::String& title)
    {
        Section s;
        s.title = title;
        s.firstKnob = (int) knobs.size();
        sections.push_back(s);
    }

    void addKnob(const char* paramId, const juce::String& text)
    {
        auto k = std::make_unique<Knob>();

        k->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
        k->slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f,
                                      juce::MathConstants<float>::pi * 2.8f, true);
        k->slider.setLookAndFeel(&laf);
        k->slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k->slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);

        k->caption.setText(text, juce::dontSendNotification);
        k->caption.setJustificationType(juce::Justification::centred);
        k->caption.setFont(laf.font(13.0f));

        k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            proc.getState(), paramId, k->slider);

        addAndMakeVisible(k->slider);
        addAndMakeVisible(k->caption);

        sections.back().count++;
        knobs.push_back(std::move(k));
    }

    // ---- skins ----------------------------------------------------------
    void applySkin(int index)
    {
        const auto& all = allSkins();
        index = juce::jlimit(0, (int) all.size() - 1, index);

        laf.setSkin(all[(size_t) index]);
        proc.setSkin(index);
        skinBox.setSelectedId(index + 1, juce::dontSendNotification);

        for (auto& k : knobs)
        {
            k->slider.setColour(juce::Slider::textBoxTextColourId, laf.text);
            k->slider.setColour(juce::Slider::textBoxHighlightColourId, laf.arc.withAlpha(0.4f));
            k->caption.setColour(juce::Label::textColourId, laf.text);
        }

        for (auto* box : { &skinBox, &presetBox })
        {
            box->setColour(juce::ComboBox::backgroundColourId, laf.panel);
            box->setColour(juce::ComboBox::textColourId, laf.text);
            box->setColour(juce::ComboBox::outlineColourId, laf.text.withAlpha(0.35f));
            box->setColour(juce::ComboBox::arrowColourId, laf.text);
            box->setColour(juce::ComboBox::focusedOutlineColourId, laf.arc);
        }

        for (auto* b : { &saveButton, &deleteButton })
        {
            b->setColour(juce::TextButton::buttonColourId, laf.panel);
            b->setColour(juce::TextButton::buttonOnColourId, laf.panel);
            b->setColour(juce::TextButton::textColourOffId, laf.text);
            b->setColour(juce::TextButton::textColourOnId, laf.text);
        }

        wave.repaint();
        repaint();
    }

    // ---- presets --------------------------------------------------------
    struct FactoryPreset { const char* name; float v[9]; };

    static const std::vector<FactoryPreset>& factoryPresets()
    {
        // order: delay ms, feedback, delay mix, rev size, rev damping, rev mix, low cut Hz, hi cut Hz, out dB
        static const std::vector<FactoryPreset> presets = {
            { "Init",         { 350.0f, 0.35f, 0.0f,  0.6f,  0.5f,  0.0f,  20.0f,  20000.0f,  0.0f } },
            { "Slapback",     { 120.0f, 0.15f, 0.35f, 0.4f,  0.6f,  0.1f,  100.0f, 9000.0f,   0.0f } },
            { "Dub Echo",     { 420.0f, 0.65f, 0.4f,  0.5f,  0.5f,  0.15f, 150.0f, 5000.0f,   0.0f } },
            { "Big Hall",     { 350.0f, 0.3f,  0.0f,  0.9f,  0.35f, 0.45f, 120.0f, 12000.0f,  0.0f } },
            { "Dream Space",  { 500.0f, 0.55f, 0.3f,  0.95f, 0.4f,  0.6f,  200.0f, 10000.0f, -1.0f } },
            { "Dark Room",    { 350.0f, 0.3f,  0.0f,  0.5f,  0.8f,  0.3f,  80.0f,  3500.0f,   0.0f } }
        };
        return presets;
    }

    static const char* paramId(int i)
    {
        static const char* ids[9] = { "delay_ms", "delay_fb", "delay_mix", "rev_size", "rev_damp",
                                      "rev_mix", "low_cut", "hi_cut", "out_db" };
        return ids[i];
    }

    // user presets live in the user's application data folder (Windows: %APPDATA%\MiniFx\Presets)
    static juce::File presetDir()
    {
        auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                       .getChildFile("MiniFx").getChildFile("Presets");
        dir.createDirectory();
        return dir;
    }

    void applyFactory(int index)
    {
        const auto& all = factoryPresets();
        if (index < 0 || index >= (int) all.size())
            return;

        const auto& p = all[(size_t) index];
        for (int i = 0; i < 9; ++i)
            if (auto* param = proc.getState().getParameter(paramId(i)))
                param->setValueNotifyingHost(param->convertTo0to1(p.v[i]));
    }

    void loadUserPreset(const juce::File& file)
    {
        if (auto xml = juce::XmlDocument::parse(file))
            if (xml->hasTagName(proc.getState().state.getType()))
                proc.getState().replaceState(juce::ValueTree::fromXml(*xml));
    }

    void scanUserFiles()
    {
        userFiles = presetDir().findChildFiles(juce::File::findFiles, false, "*.mfxpreset");
        juce::DefaultElementComparator<juce::File> cmp;
        userFiles.sort(cmp);
    }

    void refreshPresetList()
    {
        presetBox.clear(juce::dontSendNotification);

        const auto& f = factoryPresets();
        for (size_t i = 0; i < f.size(); ++i)
            presetBox.addItem(f[i].name, (int) i + 1);

        scanUserFiles();

        if (! userFiles.isEmpty())
        {
            presetBox.addSeparator();
            for (int j = 0; j < userFiles.size(); ++j)
                presetBox.addItem(userFiles[j].getFileNameWithoutExtension(), 1000 + j);
        }
    }

    // "Init 1", "Init 2", ... the first number that is not used yet
    juce::String nextInitName()
    {
        scanUserFiles();

        int next = 1;
        for (auto& f : userFiles)
        {
            const auto n = f.getFileNameWithoutExtension();
            if (n.startsWithIgnoreCase("Init "))
            {
                const auto rest = n.substring(5).trim();
                if (rest.isNotEmpty() && rest.containsOnly("0123456789"))
                    next = juce::jmax(next, rest.getIntValue() + 1);
            }
        }
        return "Init " + juce::String(next);
    }

    void saveCurrentPreset()
    {
        const auto typed = presetBox.getText().trim();

        // no name given (empty or just the default "Init") -> automatic name
        juce::String name;
        if (typed.isEmpty() || typed.equalsIgnoreCase("Init"))
            name = nextInitName();
        else
            name = juce::File::createLegalFileName(typed);

        if (name.isEmpty())
            name = nextInitName();

        auto state = proc.getState().copyState();
        state.removeProperty("skin", nullptr);   // presets hold parameters only, the skin stays as it is

        if (auto xml = state.createXml())
            xml->writeTo(presetDir().getChildFile(name + ".mfxpreset"));

        refreshPresetList();
        presetBox.setText(name, juce::dontSendNotification);
    }

    void deleteCurrentPreset()
    {
        const auto name = juce::File::createLegalFileName(presetBox.getText().trim());
        auto file = presetDir().getChildFile(name + ".mfxpreset");

        if (name.isNotEmpty() && file.existsAsFile())
        {
            file.deleteFile();
            refreshPresetList();
            presetBox.setText("", juce::dontSendNotification);
        }
    }

    MiniFx& proc;
    KnobLookAndFeel laf;
    WaveView wave;
    std::vector<Section> sections;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::ComboBox skinBox, presetBox;
    juce::TextButton saveButton { "SAVE" }, deleteButton { "DELETE" };
    juce::Array<juce::File> userFiles;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MiniFxEditor)
};

juce::AudioProcessorEditor* MiniFx::createEditor() { return new MiniFxEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MiniFx(); }
