#ifndef BUS_LISTENER_H
#define BUS_LISTENER_H

#include <stddef.h>
#include <stdint.h>

/**
 * @file BusListener.h
 * @brief Liest I2C-Verkehr aus Pegelwechseln mit, ohne Hardwarezugriff.
 */
namespace BusListener
{
    constexpr size_t AddressCount = 128; ///< Alle 7-Bit-Adressen

    /** @brief Zähler einer Adresse. */
    struct Entry
    {
        uint16_t seen;   ///< So oft angesprochen
        uint16_t acked;  ///< So oft bestätigt
    };

    /**
     * @brief Dekodiert Startbedingung, Adressbyte und Bestätigung.
     *
     * feed() bekommt jeden Pegelwechsel. Nach einer Lücke in der Beobachtung muss resync() laufen, sonst wird der erste Wechsel falsch gedeutet.
     */
    class Decoder
    {
    public:
        /** @brief Beginnt nach einer Lücke neu, die gezählten Adressen bleiben. */
        inline __attribute__((always_inline)) void resync(bool sda, bool scl)
        {
            m_sda = sda;
            m_scl = scl;
            m_reading = false;
        }

        /** @brief Verarbeitet die neuen Pegel nach einem Wechsel. */
        inline __attribute__((always_inline)) void feed(bool sda, bool scl)
        {
            if (m_scl && scl && m_sda != sda)
            {
                // SDA wechselt bei hohem SCL: fallend ist Start, steigend ist Stopp.
                m_reading = !sda;
                m_bits = 0;
                m_value = 0;
                if (!sda)
                    ++m_starts;
            }
            else if (!m_scl && scl && m_reading)
            {
                if (m_bits < 8)
                {
                    m_value = static_cast<uint8_t>((m_value << 1) | (sda ? 1 : 0));
                    ++m_bits;
                }
                else
                {
                    record(m_value >> 1, !sda);
                    m_reading = false;
                }
            }
            m_sda = sda;
            m_scl = scl;
        }

        /** @brief Gezählte Startbedingungen. */
        uint32_t starts() const { return m_starts; }

        /** @brief Zähler zu address. */
        const Entry &entry(uint8_t address) const { return m_entries[address & 0x7F]; }

        /** @brief Anzahl der verschiedenen Adressen, die angesprochen wurden. */
        size_t count() const
        {
            size_t used = 0;
            for (const Entry &entry : m_entries)
                used += entry.seen ? 1 : 0;
            return used;
        }

        /** @brief Summe aller bestätigten Adressen. */
        uint32_t ackedTotal() const
        {
            uint32_t total = 0;
            for (const Entry &entry : m_entries)
                total += entry.acked;
            return total;
        }

    private:
        /** @brief Zählt eine Adresse. */
        inline __attribute__((always_inline)) void record(uint8_t address, bool acked)
        {
            Entry &entry = m_entries[address & 0x7F];
            ++entry.seen;
            if (acked)
                ++entry.acked;
        }

        Entry m_entries[AddressCount] = {}; ///< Zähler je Adresse
        uint32_t m_starts = 0;              ///< Startbedingungen
        bool m_sda = true;                  ///< Letzter Pegel SDA
        bool m_scl = true;                  ///< Letzter Pegel SCL
        bool m_reading = false;             ///< Adressbyte läuft
        uint8_t m_bits = 0;                 ///< Gelesene Bits des Adressbytes
        uint8_t m_value = 0;                ///< Adressbyte samt Richtungsbit
    };
}

#endif // BUS_LISTENER_H
