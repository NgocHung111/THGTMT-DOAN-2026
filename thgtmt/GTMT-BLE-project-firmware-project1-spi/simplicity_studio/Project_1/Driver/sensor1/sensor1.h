#ifndef SENSOR1_H
#define SENSOR1_H

/* Sensor 1: AHT20 (I2C, dia chi 0x38).
 *
 * Ma tra ve (chung cho sensor1/sensor2):
 *    0  OK
 *   -1  loi bus / NACK / rut day / timeout
 *   -2  sai CRC (checksum)
 *   -3  chua san sang (AHT20 con busy, doc qua som)
 *   -4  gia tri nam ngoai dai do AHT20
 *
 * Cach dung khong chan (khi ghep vao firmware BLE):
 *   sensor1_init();
 *   sensor1_start();            -> hen sleeptimer >= 80 ms
 *   sensor1_read(&t, &rh);
 */

int sensor1_init(void);
int sensor1_start(void);
int sensor1_read(float *t_c, float *rh);

/* Tien loi cho project test: start + cho 80 ms (chan) + read. */
int sensor1_measure_blocking(float *t_c, float *rh);

/* Chi de test: bat = 1 thi lat 1 bit du lieu truoc khi kiem CRC (phai ra -2). */
void sensor1_test_corrupt(int enable);

#endif
