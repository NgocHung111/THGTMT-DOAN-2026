/* Project test driver: moi 0.5 s doc sensor1 (AHT20 - I2C) va sensor2 (LSM6DS3 - SPI), in ra UART.
 * In bang printf: cai "IO Stream: USART" (vcom) + "IO Stream: Retarget STDIO" + bat
 * "Enable Virtual COM UART" trong Board Control (theo Phu luc Lab 2). */

#include "app.h"
#include "Driver/common/sensor_crc.h"
#include "Driver/sensor1/sensor1.h"
#include "Driver/sensor2/sensor2.h"
#include "sl_sleeptimer.h"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define PERIOD_MS      500
#define MEASURE_MS     100     /* >= 80 ms cua AHT20 */

typedef enum { ST_IDLE, ST_WAIT_MEASURE } state_t;

static state_t  s_state;
static uint32_t s_sample_count;
static sl_sleeptimer_timer_handle_t s_sample_timer;
static sl_sleeptimer_timer_handle_t s_measure_timer;
static volatile bool s_sample_due;
static volatile bool s_measure_due;

/* Dat 1 de test gia lap loi (AHT20 -> -2 sai CRC, LSM6DS3 -> -1 sai WHO_AM_I). */
#define TEST_CORRUPT_BIT 0

static uint32_t now_ms(void)
{
  return sl_sleeptimer_tick_to_ms(sl_sleeptimer_get_tick_count());
}

static void on_sample_timer(sl_sleeptimer_timer_handle_t *handle, void *data)
{
  (void)handle;
  (void)data;
  s_sample_due = true;
}

static void on_measure_timer(sl_sleeptimer_timer_handle_t *handle, void *data)
{
  (void)handle;
  (void)data;
  s_measure_due = true;
}

static void print_aht20(int r, float t, float rh)
{
  if (r == 0) {
    printf("AHT20  : T=%.2f C  RH=%.1f %%\r\n", t, rh);
  } else {
    const char *why = (r == -1) ? "loi bus/rut day"
                    : (r == -2) ? "sai CRC"
                    : (r == -3) ? "busy" : "?";
    printf("AHT20  : loi %d (%s)\r\n", r, why);
  }
}

static void print_lsm6ds3(int r, const lsm6ds3_imu_t *imu)
{
  if (r == 0) {
    printf("LSM6DS3: T=%.2f C  Angle=(%.2f, %.2f) deg  Accel=(%.2f, %.2f, %.2f) g\r\n",
           imu->temp_c, imu->angle_x_deg, imu->angle_y_deg,
           imu->ax_g, imu->ay_g, imu->az_g);
  } else {
    printf("LSM6DS3: loi %d (loi SPI/WHO_AM_I/rut day)\r\n", r);
  }
}

void app_init(void)
{
  const uint8_t test[2] = { 0xBE, 0xEF };
  uint8_t crc = sensor_crc8(test, 2);
  printf("crc8(BE EF) = 0x%02X (dung = 0x92) %s\r\n", crc, crc == 0x92 ? "OK" : "SAI");

  int r1 = sensor1_init();
  printf("sensor1_init (AHT20)   = %d\r\n", r1);
  int r2 = sensor2_init();
  printf("sensor2_init (LSM6DS3) = %d\r\n", r2);
  printf("Chu ky doc cam bien = %u ms\r\n", (unsigned)PERIOD_MS);

#if TEST_CORRUPT_BIT
  sensor1_test_corrupt(1);
  sensor2_test_corrupt(1);
#endif

  s_state  = ST_IDLE;
  s_sample_count = 0;
  s_sample_due = true;
  s_measure_due = false;

  sl_status_t status = sl_sleeptimer_start_periodic_timer_ms(
    &s_sample_timer, PERIOD_MS, on_sample_timer, NULL, 0,
    SL_SLEEPTIMER_NO_HIGH_PRECISION_HF_CLOCKS_REQUIRED_FLAG);
  if (status != SL_STATUS_OK) {
    printf("Loi tao timer doc cam bien: 0x%08lX\r\n", (unsigned long)status);
  }
}

void app_process_action(void)
{
  uint32_t now = now_ms();

  switch (s_state) {
    case ST_IDLE:
      if (s_sample_due) {
        s_sample_due = false;
        int r = sensor1_start();
        if (r != 0) {
          print_aht20(r, 0, 0);
        }
        s_measure_due = false;
        sl_status_t status = sl_sleeptimer_start_timer_ms(
          &s_measure_timer, MEASURE_MS, on_measure_timer, NULL, 0,
          SL_SLEEPTIMER_NO_HIGH_PRECISION_HF_CLOCKS_REQUIRED_FLAG);
        if (status != SL_STATUS_OK) {
          printf("Loi tao timer cho AHT20: 0x%08lX\r\n", (unsigned long)status);
          break;
        }
        s_state = ST_WAIT_MEASURE;
      }
      break;

    case ST_WAIT_MEASURE:
      if (s_measure_due) {
        s_measure_due = false;
        float t1 = 0, h1 = 0;
        lsm6ds3_imu_t imu = { 0 };

        printf("Mau #%lu, t=%lu ms\r\n",
               (unsigned long)++s_sample_count,
               (unsigned long)now);
        int r1 = sensor1_read(&t1, &h1);
        print_aht20(r1, t1, h1);

        int r2 = sensor2_read_imu(&imu);
        print_lsm6ds3(r2, &imu);

        s_state = ST_IDLE;
      }
      break;
  }
}
