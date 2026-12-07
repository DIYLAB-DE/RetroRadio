#ifndef BT_BUS_LINK_H
#define BT_BUS_LINK_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/**
 * @file BtBusLink.h
 * @brief Transport der Textzeilen zwischen Radio (I2C-Master) und Bluetooth-Sender (I2C-Slave), ohne Hardwarezugriff.
 *
 * Sender -> Radio: Der Sender hält immer einen Block von BLOCK_SIZE Byte zum Lesen bereit: Kennung, Sitzung, Folgenummer, Länge, Daten, Prüfsumme. Ohne Daten ist die Länge 0, dann genügen dem Radio die ersten EMPTY_SIZE Byte. Ein Datenblock bleibt liegen, bis das Radio ihn mit einem Quittungsrahmen bestätigt.
 *
 * Radio -> Sender: Befehlsrahmen mit einer Textzeile oder Quittungsrahmen, beide mit Prüfsumme.
 *
 * Alle Übertragungen passen in den 32 Byte großen Puffer der I2C-Einheit des Senders. Er muss deshalb während eines Zugriffs nichts nachliefern, denn den Takt anhalten kann er nicht.
 *
 * @note Die Datei liegt in der Firmware des Radios und in der des Senders. Beide Fassungen müssen gleich sein.
 */
namespace btlink
{
    constexpr uint8_t I2C_ADDRESS = 0x42;       ///< Adresse des Senders am I2C-Bus
    constexpr uint8_t MAGIC_BLOCK = 0xB8;       ///< Kennung eines Blocks Sender -> Radio
    constexpr uint8_t MAGIC_COMMAND = 0xC1;     ///< Kennung eines Befehlsrahmens Radio -> Sender
    constexpr uint8_t MAGIC_ACK = 0xC2;         ///< Kennung eines Quittungsrahmens Radio -> Sender
    constexpr size_t BLOCK_SIZE = 32;           ///< Länge eines Blocks samt Auffüllung
    constexpr size_t BLOCK_HEADER = 4;          ///< Kennung, Sitzung, Folgenummer, Länge
    constexpr size_t CRC_SIZE = 2;              ///< Prüfsumme, höherwertiges Byte zuerst
    constexpr size_t BLOCK_DATA = BLOCK_SIZE - BLOCK_HEADER - CRC_SIZE; ///< Größte Datenmenge je Block
    constexpr size_t EMPTY_SIZE = BLOCK_HEADER + CRC_SIZE;              ///< Länge eines Blocks ohne Daten
    constexpr size_t COMMAND_HEADER = 2;        ///< Kennung und Länge
    constexpr size_t COMMAND_TEXT = 27;         ///< Längste Befehlszeile, „VERBINDE “ mit Adresse hat 26 Zeichen
    constexpr size_t FRAME_SIZE = COMMAND_HEADER + COMMAND_TEXT + CRC_SIZE; ///< Längster Rahmen Radio -> Sender
    constexpr size_t ACK_SIZE = 3 + CRC_SIZE;   ///< Kennung, Sitzung, Folgenummer, Prüfsumme
    constexpr size_t LINE_SIZE = 127;           ///< Längste Textzeile ohne Zeilenende

    /**
     * @brief Prüfsumme CRC-16/CCITT-FALSE.
     * @param data Daten
     * @param size Länge in Byte
     * @return Prüfsumme
     */
    inline uint16_t crc16(const uint8_t *data, size_t size)
    {
        uint16_t crc = 0xFFFF;
        for (size_t i = 0; i < size; ++i)
        {
            crc = static_cast<uint16_t>(crc ^ (static_cast<uint16_t>(data[i]) << 8));
            for (int bit = 0; bit < 8; ++bit)
                crc = static_cast<uint16_t>((crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1);
        }
        return crc;
    }

    /** @brief Hängt die Prüfsumme über size Byte an. @return Gesamtlänge. */
    inline size_t appendCrc(uint8_t *data, size_t size)
    {
        const uint16_t crc = crc16(data, size);
        data[size] = static_cast<uint8_t>(crc >> 8);
        data[size + 1] = static_cast<uint8_t>(crc);
        return size + CRC_SIZE;
    }

    /** @brief Prüft die Prüfsumme hinter size Byte. */
    inline bool crcMatches(const uint8_t *data, size_t size)
    {
        const uint16_t crc = crc16(data, size);
        return data[size] == static_cast<uint8_t>(crc >> 8) && data[size + 1] == static_cast<uint8_t>(crc);
    }

    /**
     * @brief Baut einen Befehlsrahmen.
     * @param line Befehlszeile ohne Zeilenende, 1 bis COMMAND_TEXT Zeichen
     * @param out Ziel mit FRAME_SIZE Byte
     * @return Länge des Rahmens, 0 bei leerer oder zu langer Zeile
     */
    inline size_t buildCommand(const char *line, uint8_t (&out)[FRAME_SIZE])
    {
        const size_t length = strlen(line);
        if (length == 0 || length > COMMAND_TEXT)
            return 0;
        out[0] = MAGIC_COMMAND;
        out[1] = static_cast<uint8_t>(length);
        memcpy(out + COMMAND_HEADER, line, length);
        return appendCrc(out, COMMAND_HEADER + length);
    }

    /**
     * @brief Prüft einen Befehlsrahmen und holt die Zeile heraus.
     * @param data Empfangene Bytes
     * @param size Anzahl
     * @param line Ziel mit COMMAND_TEXT + 1 Zeichen
     * @return false bei falscher Kennung, Länge oder Prüfsumme und bei Steuerzeichen
     */
    inline bool parseCommand(const uint8_t *data, size_t size, char (&line)[COMMAND_TEXT + 1])
    {
        if (size < COMMAND_HEADER + 1 + CRC_SIZE || size > FRAME_SIZE || data[0] != MAGIC_COMMAND)
            return false;
        const size_t length = data[1];
        if (length + COMMAND_HEADER + CRC_SIZE != size || !crcMatches(data, size - CRC_SIZE))
            return false;
        for (size_t i = 0; i < length; ++i)
        {
            if (data[COMMAND_HEADER + i] < 0x20 || data[COMMAND_HEADER + i] > 0x7E)
                return false;
        }
        memcpy(line, data + COMMAND_HEADER, length);
        line[length] = '\0';
        return true;
    }

    /**
     * @brief Ausgangsseite des Senders: sammelt Textzeilen und stellt sie blockweise zum Lesen bereit.
     *
     * Nicht threadsicher, alle Aufrufe aus demselben Task. Den Block liest der I2C-Task aus einer Kopie.
     */
    class Outbox
    {
    public:
        static constexpr size_t CAPACITY = 1536; ///< Puffer für noch nicht abgeholte Zeilen, reicht für eine Suche mit 16 benannten Geräten, während das Radio abholt

        /**
         * @brief Beginnt eine neue Sitzung: verwirft alles Ungelesene und kennzeichnet die folgenden Blöcke neu.
         * @param session Sitzungskennung, ungleich der vorigen
         */
        void restart(uint8_t session)
        {
            m_session = session;
            m_sequence = 0;
            m_head = m_used = m_inFlight = 0;
            rebuild();
        }

        /** @brief Laufende Sitzungskennung. */
        uint8_t session() const { return m_session; }

        /**
         * @brief Reiht eine Zeile ein.
         * @param line Zeile ohne Zeilenende
         * @return false, wenn sie nicht ganz hineinpasst, sie wird dann vollständig verworfen
         */
        bool push(const char *line)
        {
            const size_t length = strlen(line);
            if (length == 0 || length > LINE_SIZE || m_used + length + 1 > CAPACITY)
            {
                ++m_dropped;
                return false;
            }
            for (size_t i = 0; i <= length; ++i)
                m_ring[(m_head + m_used + i) % CAPACITY] = i < length ? line[i] : '\n';
            m_used += length + 1;
            if (m_inFlight == 0)
                next();
            return true;
        }

        /**
         * @brief Wertet einen Quittungsrahmen aus und stellt danach den nächsten Block bereit.
         * @return true, wenn der Rahmen gültig war, auch bei einer Quittung für einen schon bestätigten Block
         */
        bool acknowledge(const uint8_t *data, size_t size)
        {
            if (size != ACK_SIZE || data[0] != MAGIC_ACK || !crcMatches(data, ACK_SIZE - CRC_SIZE))
                return false;
            if (m_inFlight == 0 || data[1] != m_session || data[2] != m_sequence)
                return true;
            m_head = (m_head + m_inFlight) % CAPACITY;
            m_used -= m_inFlight;
            m_inFlight = 0;
            next();
            return true;
        }

        /** @brief Aktueller Block, immer BLOCK_SIZE Byte. */
        const uint8_t *block() const { return m_block; }

        /** @brief Zählt jeden neuen Blockinhalt. */
        uint32_t version() const { return m_version; }

        /** @brief Wegen vollen Puffers verworfene Zeilen. */
        uint32_t dropped() const { return m_dropped; }

        /** @brief Noch nicht bestätigte Bytes. */
        size_t pending() const { return m_used; }

    private:
        /** @brief Stellt den nächsten Datenblock bereit oder, ohne Daten, einen leeren. */
        void next()
        {
            if (m_used > 0)
            {
                m_inFlight = m_used < BLOCK_DATA ? m_used : BLOCK_DATA;
                // Folgenummer 0 bleibt dem Zustand nach restart() vorbehalten.
                m_sequence = static_cast<uint8_t>(m_sequence == 255 ? 1 : m_sequence + 1);
            }
            rebuild();
        }

        /** @brief Schreibt m_block aus dem Ring neu. */
        void rebuild()
        {
            memset(m_block, 0, sizeof(m_block));
            m_block[0] = MAGIC_BLOCK;
            m_block[1] = m_session;
            m_block[2] = m_sequence;
            m_block[3] = static_cast<uint8_t>(m_inFlight);
            for (size_t i = 0; i < m_inFlight; ++i)
                m_block[BLOCK_HEADER + i] = static_cast<uint8_t>(m_ring[(m_head + i) % CAPACITY]);
            appendCrc(m_block, BLOCK_HEADER + m_inFlight);
            ++m_version;
        }

        char m_ring[CAPACITY] = {};        ///< Zeilen mit Zeilenende
        size_t m_head = 0;                 ///< Erstes noch nicht bestätigtes Zeichen
        size_t m_used = 0;                 ///< Belegte Zeichen ab m_head
        size_t m_inFlight = 0;             ///< Zeichen im aktuellen Block
        uint8_t m_session = 0;             ///< Sitzungskennung
        uint8_t m_sequence = 0;            ///< Folgenummer des aktuellen Blocks
        uint8_t m_block[BLOCK_SIZE] = {};  ///< Aktueller Block
        uint32_t m_version = 0;            ///< Zählt rebuild()
        uint32_t m_dropped = 0;            ///< Verworfene Zeilen
    };

    /** @brief Ergebnis eines gelesenen Blocks im Radio. */
    enum class BlockResult : uint8_t
    {
        Invalid,   ///< Kennung, Länge oder Prüfsumme falsch
        Truncated, ///< Gültiger Kopf mit Daten, aber zu kurz gelesen: mit BLOCK_SIZE wiederholen
        Empty,     ///< Keine Daten
        Data,      ///< Neue Daten, quittieren
        Duplicate  ///< Schon bekannte Daten, nur noch einmal quittieren
    };

    /** @brief Eingangsseite des Radios: prüft Blöcke und erkennt Wiederholungen und neue Sitzungen. */
    class Inbox
    {
    public:
        /** @brief Vergisst Sitzung und Folgenummer. */
        void reset()
        {
            m_known = false;
            m_sequence = 0;
        }

        /**
         * @brief Wertet gelesene Bytes aus.
         * @param data Gelesene Bytes
         * @param size Anzahl, EMPTY_SIZE bis BLOCK_SIZE
         * @param newSession Wird true, wenn die Sitzung gewechselt hat. Eine angefangene Zeile ist dann zu verwerfen
         * @return Ergebnis, bei Data stehen die Daten in payload() und length()
         */
        BlockResult accept(const uint8_t *data, size_t size, bool &newSession)
        {
            newSession = false;
            if (size < EMPTY_SIZE || data[0] != MAGIC_BLOCK || data[3] > BLOCK_DATA)
                return BlockResult::Invalid;
            const size_t length = data[3];
            if (size < BLOCK_HEADER + length + CRC_SIZE)
                return BlockResult::Truncated;
            if (!crcMatches(data, BLOCK_HEADER + length))
                return BlockResult::Invalid;
            if (!m_known || data[1] != m_session)
            {
                newSession = m_known;
                m_known = true;
                m_session = data[1];
                m_sequence = 0;
            }
            if (length == 0)
                return BlockResult::Empty;
            if (data[2] == m_sequence)
                return BlockResult::Duplicate;
            m_sequence = data[2];
            m_length = length;
            memcpy(m_payload, data + BLOCK_HEADER, length);
            return BlockResult::Data;
        }

        /** @brief Baut die Quittung zum zuletzt angenommenen Block. @return Länge des Rahmens. */
        size_t buildAck(uint8_t (&out)[ACK_SIZE]) const
        {
            out[0] = MAGIC_ACK;
            out[1] = m_session;
            out[2] = m_sequence;
            return appendCrc(out, ACK_SIZE - CRC_SIZE);
        }

        /** @brief Daten des letzten Blocks mit Ergebnis Data. */
        const uint8_t *payload() const { return m_payload; }

        /** @brief Anzahl der Datenbytes dazu. */
        size_t length() const { return m_length; }

    private:
        bool m_known = false;                ///< m_session gilt
        uint8_t m_session = 0;               ///< Sitzung des Senders
        uint8_t m_sequence = 0;              ///< Folgenummer des letzten Datenblocks
        uint8_t m_payload[BLOCK_DATA] = {};  ///< Daten des letzten Blocks
        size_t m_length = 0;                 ///< Länge dazu
    };
}

#endif // BT_BUS_LINK_H
