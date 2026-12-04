# Parking UC Smart

Sistema de control de acceso y disponibilidad para estacionamiento a escala (4 espacios) con **Arduino UNO** (Arquitectura A), máquina de estados no bloqueante con `millis()`, pantalla LCD 16×2 I2C, control de luz con LDR + LED y telemetría por puerto serie.

## Conexiones y pines
- **Sensor IR de entrada:** `D2`
- **Sensor IR de salida:** `D3`
- **Servomotor (barrera):** `D4`
- **LED indicador de luz baja:** `D8` (con resistencia de `220 Ω`)
- **LDR (sensor de luz / ADC):** `A0` (divisor de voltaje con resistencia de `10 kΩ`)
- **LCD 16×2 I2C (`0x27`):** `SDA` (`A4`) y `SCL` (`A5`)

## Cómo ejecutarlo
1. Abre el archivo `.ino` en **Arduino IDE**.
2. Verifica las librerías (`Wire`, `LiquidCrystal_I2C`, `Servo`) y selecciona la placa **Arduino UNO** y su puerto COM.
3. Ajusta `UMBRAL_OSCURIDAD` según la iluminación real del entorno si es necesario.
4. Sube el código y abre el **Monitor Serie** a `9600` baudios para observar la trama `PARK;libres=...;cap=...;ldr=...;luz_baja=...;estado=...`.
