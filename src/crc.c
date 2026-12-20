#include "crc.h"

uint8_t crc8(const uint8_t *data, size_t len)
{
    uint8_t crc = 0x00u;
    size_t  i;
    int     b;

    for (i = 0u; i < len; i++) {
        crc ^= data[i];
        for (b = 0; b < 8; b++) {
            if ((crc & 0x80u) != 0u) {
                crc = (uint8_t)((crc << 1) ^ 0x07u);
            } else {
                crc = (uint8_t)(crc << 1);
            }
        }
    }
    return crc;
}

uint16_t crc16_modbus_update(uint16_t crc, uint8_t byte)
{
    int b;

    crc ^= (uint16_t)byte;
    for (b = 0; b < 8; b++) {
        if ((crc & 0x0001u) != 0u) {
            crc = (uint16_t)((crc >> 1) ^ 0xA001u);
        } else {
            crc = (uint16_t)(crc >> 1);
        }
    }
    return crc;
}

uint16_t crc16_modbus(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFFu;
    size_t   i;

    for (i = 0u; i < len; i++) {
        crc = crc16_modbus_update(crc, data[i]);
    }
    return crc;
}

uint32_t crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t   i;
    int      b;

    for (i = 0u; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (b = 0; b < 8; b++) {
            if ((crc & 0x00000001u) != 0u) {
                crc = (crc >> 1) ^ 0xEDB88320u;
            } else {
                crc >>= 1;
            }
        }
    }
    return ~crc;
}
