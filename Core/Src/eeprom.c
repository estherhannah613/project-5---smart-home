#include "eeprom.h"

extern SPI_HandleTypeDef hspi1;  // declared in spi.c
#define CmdRDSR  0x05
#define USER_ADDR(u) ((u) * 16)

uint8_t SpiTxn(uint8_t data) {
    uint8_t rx;
    HAL_SPI_TransmitReceive(&hspi1, &data, &rx, 1, HAL_MAX_DELAY);
    return rx;
}


  // Read Status Register

static void EepromWaitForWriteComplete(void) {
    uint8_t cmd = CmdRDSR;
    uint8_t status = 0x01; // assume busy
    do {
        EEPROM_CS_LOW();
        HAL_SPI_Transmit(&hspi1, &cmd, 1, HAL_MAX_DELAY);
        HAL_SPI_Receive(&hspi1, &status, 1, HAL_MAX_DELAY);
        EEPROM_CS_HIGH();
    } while (status & 0x01); // WIP bit
}

void EepromWriteEnable(void) {
    uint8_t cmd = CmdWriteEnable;
    EEPROM_CS_LOW();
    HAL_Delay(1);
    HAL_SPI_Transmit(&hspi1, &cmd, 1, HAL_MAX_DELAY);
    EEPROM_CS_HIGH();
    HAL_Delay(1);
}

void EepromWriteByte(uint16_t addr, uint8_t data) {
    uint8_t buf[3];
    buf[0] = CmdWrite;
    buf[1] = (addr >> 8) & 0xFF;
    buf[2] = addr & 0xFF;

    EepromWriteEnable();

    EEPROM_CS_LOW();
    HAL_Delay(1);
    HAL_SPI_Transmit(&hspi1, buf, 3, HAL_MAX_DELAY);
    HAL_SPI_Transmit(&hspi1, &data, 1, HAL_MAX_DELAY);
    EEPROM_CS_HIGH();
    HAL_Delay(1);

    // instead of blind 5ms delay:
    EepromWaitForWriteComplete();
}

uint8_t EepromReadByte(uint16_t addr) {
    uint8_t buf[3];
    uint8_t data;

    buf[0] = CmdRead;
    buf[1] = (addr >> 8) & 0xFF;
    buf[2] = addr & 0xFF;

    EEPROM_CS_LOW();
    HAL_SPI_Transmit(&hspi1, buf, 3, HAL_MAX_DELAY);
    HAL_SPI_Receive(&hspi1, &data, 1, HAL_MAX_DELAY);
    EEPROM_CS_HIGH();

    return data;
}

//void eeprom_write_password(char *pass) {
//    for (int i = 0; i < 4; i++) {
//        EepromWriteByte(0x0000 + i, pass[i]);
//    }
//}
//
//void eeprom_read_password(char *pass) {
//    for (int i = 0; i < 4; i++) {
//        pass[i] = EepromReadByte(0x0000 + i);
//    }
//}


void eeprom_write_password(uint8_t user, const char *password) {
    for (int i = 0; i < PASSWORD_LENGTH; i++) {
        EepromWriteByte(USER_ADDR(user) + i, password[i]);
    }
}

void eeprom_read_password(uint8_t user, char *password_out) {
    for (int i = 0; i < PASSWORD_LENGTH; i++) {
        password_out[i] = EepromReadByte(USER_ADDR(user) + i);
    }
    password_out[PASSWORD_LENGTH] = '\0';
}

