#include "filter.h"
#include <string.h>

void filter_reset(signal_filter_t *f)
{
  memset(f, 0, sizeof(signal_filter_t));
}

static void sort_floats(float *arr, uint8_t n)
{
  for (uint8_t i = 0; i < n; i++) {
    for (uint8_t j = i + 1; j < n; j++) {
      if (arr[j] < arr[i]) {
        float tmp = arr[i];
        arr[i] = arr[j];
        arr[j] = tmp;
      }
    }
  }
}

float filter_update(signal_filter_t *f, float new_val, app_filter_mode_t mode)
{
  f->buf[f->idx] = new_val;
  f->idx = (uint8_t)((f->idx + 1U) % FILTER_WINDOW_SIZE);
  if (f->count < FILTER_WINDOW_SIZE) {
    f->count++;
  }

  if (mode == FILTER_NONE || f->count == 0) {
    return new_val;
  }

  if (mode == FILTER_MOVING_AVG) {
    float sum = 0.0f;
    for (uint8_t i = 0; i < f->count; i++) {
      sum += f->buf[i];
    }
    return sum / (float)f->count;
  }

  // FILTER_MEDIAN
  float temp[FILTER_WINDOW_SIZE];
  memcpy(temp, f->buf, f->count * sizeof(float));
  sort_floats(temp, f->count);
  return temp[f->count / 2U];
}
