#ifndef KNOB_GLIDE_H
#define KNOB_GLIDE_H

#include <stdint.h>

/**
 * @brief Führt die Markierung des Lautstärkereglers weich an eine Lautstärke heran, die sich ohne Finger geändert hat.
 *
 * Eine Taste am Bluetooth-Gerät springt um mehrere Stufen, und jede Stufe sind 36 Grad. Die Markierung folgt dem Ziel wie an einer gedämpften Feder: Sie fährt sanft an, läuft durch und kommt ohne Überschwingen zum Stehen. Kommt währenddessen ein neues Ziel, behält sie ihre Geschwindigkeit.
 */
class KnobGlide
{
public:
    static constexpr float DEGREES_PER_STEP = 36.0f; ///< Winkel der Markierung je Lautstärkestufe
    static constexpr int MAX_STEPS = 20;             ///< Größere Änderungen stellen die Markierung sofort, sonst liefe sie mehrfach um den Regler
    static constexpr float SMOOTH_TIME_S = 0.16f;    ///< Zeitmaß der Feder, nach rund dem Doppelten sind neun Zehntel des Wegs geschafft
    static constexpr float REST_DEGREES = 0.75f;     ///< Ab diesem Restweg steht die Markierung am Ziel
    static constexpr float REST_SPEED = 30.0f;       ///< Dazu muss sie langsamer sein als diese Grad je Sekunde
    static constexpr uint32_t FRAME_MS = 20;         ///< Kürzester Abstand zweier Schritte, begrenzt das Neuzeichnen
    static constexpr uint32_t MAX_ELAPSED_MS = 60;   ///< Längste angerechnete Zeit je Schritt, nach einer Pause der Ansicht springt die Markierung nicht

    /**
     * @brief Meldet eine geänderte Lautstärke.
     * @param from Bisherige Stufe
     * @param to Neue Stufe
     * @param allowed false, wenn die Markierung sofort stehen soll, etwa beim Stummschalten
     */
    void change(int from, int to, bool allowed)
    {
        const int steps = to > from ? to - from : from - to;
        if (steps == 0)
            return;
        m_active = allowed && steps <= MAX_STEPS;
    }

    /** @brief Beendet das Gleiten, der Aufrufer stellt die Markierung danach selbst. */
    void stop()
    {
        m_active = false;
        m_velocity = 0.0f;
    }

    bool active() const { return m_active; } ///< Die Markierung ist unterwegs

    /**
     * @brief Bewegt die Markierung einen Schritt zum Ziel, in jedem Durchlauf der Ansicht aufrufen.
     * @param degrees Winkel der Markierung, am Ziel genau volume * DEGREES_PER_STEP
     * @param volume Stufe, zu der sie läuft
     * @param now millis()
     * @return true, wenn sich der Winkel geändert hat und der Regler neu zu zeichnen ist
     */
    bool advance(float &degrees, int volume, uint32_t now)
    {
        if (!m_active)
        {
            m_lastMs = now;
            m_velocity = 0.0f;
            return false;
        }
        const uint32_t elapsed = now - m_lastMs;
        if (elapsed < FRAME_MS)
            return false;
        m_lastMs = now;

        // Kritisch gedämpfte Feder in geschlossener Form, der Nenner nähert die e-Funktion an.
        const float target = static_cast<float>(volume) * DEGREES_PER_STEP;
        const float seconds = static_cast<float>(elapsed > MAX_ELAPSED_MS ? MAX_ELAPSED_MS : elapsed) / 1000.0f;
        const float omega = 2.0f / SMOOTH_TIME_S;
        const float x = omega * seconds;
        const float decay = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
        const float offset = degrees - target;
        const float push = (m_velocity + omega * offset) * seconds;
        float next = target + (offset + push) * decay;
        m_velocity = (m_velocity - omega * push) * decay;

        // Am Ziel, oder der Schritt liefe darüber hinaus: Die Markierung steht genau auf der Stufe.
        const float rest = magnitude(target - next);
        if ((rest < REST_DEGREES && magnitude(m_velocity) < REST_SPEED) || (offset < 0.0f) != (next - target < 0.0f))
        {
            next = target;
            m_velocity = 0.0f;
            m_active = false;
        }
        degrees = next;
        return true;
    }

private:
    static float magnitude(float value) { return value < 0.0f ? -value : value; } ///< Betrag

    bool m_active = false;    ///< Die Markierung ist unterwegs
    uint32_t m_lastMs = 0;    ///< Zeit des letzten Schritts, ohne Gleiten die des letzten Aufrufs
    float m_velocity = 0.0f;  ///< Geschwindigkeit in Grad je Sekunde
};

#endif // KNOB_GLIDE_H
