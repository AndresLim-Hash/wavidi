// Ayuda de WAVIDI: recorridos sobre la ventana real y el "?" de cada sección. Copiado de apeSCape/src/ui/Guide.h.
// Todo vive dentro del lienzo de 1200 x 780, así que se escala con la ventana.
#pragma once

#include "Tema.h"
#include <functional>

class Guide : public juce::Component, private juce::Timer
{
public:
    struct Step
    {
        juce::String title, text;
        std::function<juce::Rectangle<int>()> target;     // en coordenadas del lienzo; vacío: toda la ventana
        juce::String action;                                // "Pruébalo": qué hacer con el control ahora
        juce::String tip;                                   // "Ten en cuenta": un detalle útil
        // Dentro de lo iluminado, los controles concretos del paso, marcados uno a uno (opcional).
        std::function<std::vector<juce::Rectangle<int>>()> focus;
    };

    Guide()
    {
        setVisible (false);
        setWantsKeyboardFocus (true);
        for (auto* b : { &back, &next, &close })
        {
            b->setColour (juce::TextButton::textColourOffId, Theme::text);
            addAndMakeVisible (b);
        }
        back.setTooltip (Theme::u8 ("Paso anterior (flecha izquierda)."));
        next.setTooltip (Theme::u8 ("Paso siguiente (flecha derecha o Intro)."));
        close.setTooltip (Theme::u8 ("Cierra la guía (Esc). No cambia nada."));
        back.onClick = [this] { show (current - 1); };
        next.onClick = [this] { if (current + 1 < (int) steps.size()) show (current + 1); else stop(); };
        close.onClick = [this] { stop(); };
        dontShow.setColour (juce::ToggleButton::textColourId, Theme::dim);
        dontShow.setColour (juce::ToggleButton::tickColourId, Theme::accent);
        dontShow.setTooltip (Theme::u8 ("Marcado, el tour no se abrirá solo en ninguna instancia nueva de WAVIDI en este ordenador. "
                                        "Siempre puedes verlo desde el botón ? de la cabecera."));
        addChildComponent (dontShow);
    }

    /** Abre un recorrido (sustituye al que hubiera) desde su primer paso. */
    void start (std::vector<Step> newSteps, const juce::String& tourName, juce::Colour colour, bool offerDontShow = false)
    {
        onFinished = nullptr;
        dontShow.setVisible (offerDontShow);
        dontShow.setToggleState (false, juce::dontSendNotification);
        steps = std::move (newSteps);
        name = tourName;
        tint = colour;
        if (steps.empty())
            return;
        next.setColour (juce::TextButton::buttonColourId, tint.withAlpha (0.35f));
        setVisible (true);
        toFront (true);
        show (0);
        startTimerHz (30);
    }

    /** Se llama una vez cuando termina el recorrido abierto (cerrado, terminado o Esc), con si se marcó
        "no volver a mostrar". Se asigna después de start(). */
    std::function<void (bool dontShowAgain)> onFinished;

    void stop()
    {
        stopTimer();
        setVisible (false);
        if (auto done = std::move (onFinished))
        {
            onFinished = nullptr;
            done (dontShow.isVisible() && dontShow.getToggleState());
        }
    }

    bool isRunning() const noexcept { return isVisible(); }
    const juce::String& tourName() const noexcept { return name; }

    // Para las comprobaciones de la interfaz (tests/UiSnapshot).
    int stepCount() const noexcept { return (int) steps.size(); }
    const Step& step (int index) const { return steps[(size_t) index]; }
    void showStep (int index) { show (index); }
    juce::Rectangle<float> spotArea() const noexcept { return spot; }
    juce::Rectangle<float> bubbleArea() const noexcept { return bubble; }
    juce::Rectangle<int> targetArea() const noexcept { return lastTarget; }
    juce::ToggleButton& dontShowButton() noexcept { return dontShow; }
    juce::TextButton& nextButton() noexcept { return next; }
    juce::TextButton& backButton() noexcept { return back; }

    void resized() override { layout(); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
            stop();
        else if (key == juce::KeyPress::rightKey || key == juce::KeyPress::returnKey)
            next.onClick();
        else if (key == juce::KeyPress::leftKey && current > 0)
            show (current - 1);
        else
            return false;
        return true;
    }

    // Dentro del contorno, el control de debajo funciona como siempre; el bocadillo y el resto oscurecido son de la guía.
    bool hitTest (int x, int y) override { return ! spot.contains ((float) x, (float) y) || bubble.contains ((float) x, (float) y); }
    void mouseDown (const juce::MouseEvent&) override {}

    void paint (juce::Graphics& g) override
    {
        if (steps.empty())
            return;

        // Todo oscurecido salvo lo que se explica.
        juce::Path shade;
        shade.addRectangle (getLocalBounds().toFloat());
        if (! spot.isEmpty())
            shade.addRoundedRectangle (spot, 8.0f);
        shade.setUsingNonZeroWinding (false);
        g.setColour (juce::Colours::black.withAlpha (0.72f));
        g.fillPath (shade);
        if (! spot.isEmpty())
        {
            const float wave = 0.5f + 0.5f * std::sin (pulse);
            g.setColour (tint.withAlpha (0.25f + 0.35f * wave));
            g.drawRoundedRectangle (spot.expanded (2.0f + 2.0f * wave), 10.0f, 2.0f);
            g.setColour (tint);
            g.drawRoundedRectangle (spot, 8.0f, 2.0f);
            for (const auto& r : focusRects)
            {
                g.setColour (tint.withAlpha (0.10f + 0.10f * wave));
                g.fillRoundedRectangle (r, 6.0f);
                g.setColour (tint.withAlpha (0.9f));
                g.drawRoundedRectangle (r, 6.0f, 1.4f);
            }
        }

        g.setColour (Theme::panelTop);
        g.fillRoundedRectangle (bubble, 9.0f);
        g.setColour (tint.withAlpha (0.8f));
        g.drawRoundedRectangle (bubble.reduced (0.5f), 9.0f, 1.2f);

        auto area = bubble.reduced (pad);
        const auto& st = steps[(size_t) current];
        g.setColour (tint);
        g.setFont (Theme::mayus (12.0f));
        g.drawFittedText (st.title, area.removeFromTop (titleHeight).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        area.removeFromTop (6.0f);
        const auto text = textFor (area.getWidth());
        text.draw (g, area.removeFromTop (text.getHeight()));

        // Progreso: un punto por paso y "n / total".
        area.removeFromTop (12.0f);
        const auto dots = area.removeFromTop (dotsHeight);
        const int n = (int) steps.size();
        const float spacing = std::min (12.0f, (dots.getWidth() - 150.0f) / (float) std::max (1, n));
        for (int i = 0; i < n; ++i)
        {
            const bool here = i == current;
            g.setColour (here ? tint : tint.withAlpha (i < current ? 0.55f : 0.22f));
            const float r = here ? 4.0f : 3.0f;
            g.fillEllipse (dots.getX() + spacing * (float) i + 4.0f - r, dots.getCentreY() - r, 2.0f * r, 2.0f * r);
        }
        g.setColour (Theme::dim);
        g.setFont (Theme::font (11.5f));
        g.drawText (name + Theme::u8 ("  \xc2\xb7  ") + juce::String (current + 1) + " / " + juce::String (n), dots, juce::Justification::centredRight);
    }

private:
    void show (int index)
    {
        if (steps.empty())
            return;
        current = juce::jlimit (0, (int) steps.size() - 1, index);
        back.setEnabled (current > 0);
        next.setButtonText (current + 1 < (int) steps.size() ? "Siguiente" : "Terminar");
        lastTarget = {};
        layout();
        repaint();
        if (isShowing())
            grabKeyboardFocus();
    }

    juce::TextLayout textFor (float width) const
    {
        const auto& st = steps[(size_t) current];
        juce::AttributedString text;
        text.append (st.text, Theme::letra (12.5f), Theme::text);
        if (st.action.isNotEmpty())
        {
            text.append ("\n\n", Theme::font (6.0f), Theme::text);
            text.append (Theme::u8 ("Pruébalo: "), Theme::mayus (10.5f), tint);
            text.append (st.action, Theme::letra (12.0f), Theme::text);
        }
        if (st.tip.isNotEmpty())
        {
            text.append ("\n", Theme::font (6.0f), Theme::text);
            text.append ("Ten en cuenta: ", Theme::mayus (10.5f), tint.interpolatedWith (Theme::text, 0.35f));
            text.append (st.tip, Theme::letra (12.0f), Theme::dim);
        }
        text.setLineSpacing (3.0f);
        juce::TextLayout result;
        result.createLayout (text, width);
        return result;
    }

    // El bocadillo va debajo del control, encima o a un lado: siempre dentro de la ventana y nunca sobre él.
    void layout()
    {
        if (steps.empty())
            return;
        const auto& st = steps[(size_t) current];
        const auto bounds = getLocalBounds().toFloat();
        lastTarget = st.target ? st.target() : juce::Rectangle<int>();
        spot = lastTarget.isEmpty() ? juce::Rectangle<float>() : lastTarget.toFloat().expanded (6.0f);
        focusRects.clear();
        if (st.focus)
            for (const auto& r : st.focus())
                if (! r.isEmpty())
                    focusRects.push_back (r.toFloat().expanded (3.0f));

        const float textHeight = textFor (bubbleWidth - 2 * pad).getHeight();
        const float checkHeight = dontShow.isVisible() ? 28.0f : 0.0f;
        const float height = pad + titleHeight + 6.0f + textHeight + 12.0f + dotsHeight + 10.0f + checkHeight + buttonsHeight + pad;
        juce::Rectangle<float> b (bubbleWidth, height);

        const auto inside = bounds.reduced (8.0f);
        if (spot.isEmpty())
            b.setCentre (bounds.getCentre());
        else
        {
            const juce::Rectangle<float> places[] {
                b.withPosition (spot.getX(), spot.getBottom() + 12.0f),
                b.withPosition (spot.getX(), spot.getY() - 12.0f - height),
                b.withPosition (spot.getRight() + 12.0f, spot.getCentreY() - height * 0.5f),
                b.withPosition (spot.getX() - 12.0f - bubbleWidth, spot.getCentreY() - height * 0.5f) };
            bool placed = false;
            for (auto p : places)
            {
                p = p.constrainedWithin (inside);
                if (inside.contains (p) && ! p.intersects (spot))
                {
                    b = p;
                    placed = true;
                    break;
                }
            }
            if (! placed)       // un control casi tan grande como la ventana: el bocadillo va a una esquina
                b = b.withPosition (bounds.getRight() - 8.0f - bubbleWidth, bounds.getBottom() - 8.0f - height);
        }
        bubble = b.constrainedWithin (inside);

        auto lower = bubble.reduced (pad);
        auto buttons = lower.removeFromBottom (buttonsHeight).toNearestInt();
        if (dontShow.isVisible())
            dontShow.setBounds (lower.removeFromBottom (checkHeight).toNearestInt().withTrimmedBottom (4));
        close.setBounds (buttons.removeFromLeft (80));
        next.setBounds (buttons.removeFromRight (100));
        buttons.removeFromRight (6);
        back.setBounds (buttons.removeFromRight (90));
    }

    void timerCallback() override
    {
        // Un latido lento en el contorno, que además sigue a su control si cambia de sitio o aparece y desaparece
        // (otro modo de disparo muestra otros mandos, por ejemplo).
        pulse += 0.06f;
        if (pulse > juce::MathConstants<float>::twoPi)
            pulse -= juce::MathConstants<float>::twoPi;
        if (! steps.empty() && steps[(size_t) current].target && steps[(size_t) current].target() != lastTarget)
        {
            layout();
            repaint();
        }
        repaint (spot.expanded (6.0f).getSmallestIntegerContainer());
    }

    std::vector<Step> steps;
    juce::String name;
    juce::Colour tint = Theme::accent;
    int current = 0;
    float pulse = 0.0f;
    juce::Rectangle<int> lastTarget;
    juce::Rectangle<float> spot, bubble;
    std::vector<juce::Rectangle<float>> focusRects;
    juce::TextButton back { "Anterior" }, next { "Siguiente" }, close { "Cerrar" };
    juce::ToggleButton dontShow { Theme::u8 ("No volver a abrir este tour solo (en ninguna instancia)") };

    static constexpr float bubbleWidth = 380.0f, pad = 16.0f, titleHeight = 24.0f, buttonsHeight = 30.0f, dotsHeight = 14.0f;
};

/** El "?" pequeño de cada sección: abre la guía de esa sección. */
class HelpDot : public juce::Button
{
public:
    explicit HelpDot (juce::Colour colour = Theme::accent) : juce::Button ("?"), tint (colour) { setSize (18, 18); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (15.0f, 15.0f);
        g.setColour (tint.withAlpha (down ? 0.6f : over ? 0.4f : 0.14f));
        g.fillEllipse (r);
        g.setColour (over ? Theme::text : tint.withAlpha (0.85f));
        g.drawEllipse (r.reduced (0.5f), 1.0f);
        g.setFont (Theme::caps (10.5f));
        g.drawText ("?", r.translated (0.0f, 0.5f), juce::Justification::centred);
    }

private:
    juce::Colour tint;
};
