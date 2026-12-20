#ifndef CRC_H
#define CRC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 常用 CRC 校验，全部按位计算（不占查表 Flash），适合资源紧张的 MCU。
 * 如需更高吞吐，可自行改成 256 项查表实现，接口保持不变。
 */
uint8_t  crc8(const uint8_t *data, size_t len);          /* poly 0x07, init 0x00 */
uint16_t crc16_modbus(const uint8_t *data, size_t len);  /* poly 0xA001(反射), init 0xFFFF */
uint16_t crc16_modbus_update(uint16_t crc, uint8_t byte); /* 逐字节更新，便于流式计算 */
uint32_t crc32(const uint8_t *data, size_t len);         /* poly 0xEDB88320(反射), init 0xFFFFFFFF */

#ifdef __cplusplus
}
#endif

#endif /* CRC_H */
