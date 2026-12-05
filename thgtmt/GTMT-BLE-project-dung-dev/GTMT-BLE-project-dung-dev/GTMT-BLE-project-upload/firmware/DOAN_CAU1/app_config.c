#include "app_config.h"
#include "nvm3.h"
#include "nvm3_default.h"
#include <string.h>

#define APP_CFG_NVM3_KEY   0x1001U
#define APP_CFG_MAGIC      0xA55AU

typedef struct {
  uint16_t magic;
  app_config_t cfg;
} nvm3_cfg_blob_t;

app_config_t g_app_cfg;

void app_config_reset_defaults(void)
{
  g_app_cfg.sample_period_ms = 2000U;
  g_app_cfg.filter_mode      = FILTER_MOVING_AVG;
  g_app_cfg.fields_mask      = 0x0FU;
  g_app_cfg.adv_interval_ms  = 500U;
  g_app_cfg.device_id        = 1U;
  g_app_cfg.tx_power_1m      = -59;
}

sl_status_t app_config_init(void)
{
  Ecode_t err = nvm3_initDefault();
  if (err != ECODE_NVM3_OK) {
    app_config_reset_defaults();
    return SL_STATUS_FAIL;
  }

  uint32_t obj_type = 0;
  size_t len = 0;
  err = nvm3_getObjectInfo(nvm3_defaultHandle, APP_CFG_NVM3_KEY, &obj_type, &len);

  if (err == ECODE_NVM3_OK && len == sizeof(nvm3_cfg_blob_t)) {
    nvm3_cfg_blob_t blob;
    if (nvm3_readData(nvm3_defaultHandle, APP_CFG_NVM3_KEY, &blob, sizeof(blob)) == ECODE_NVM3_OK
        && blob.magic == APP_CFG_MAGIC) {
      memcpy(&g_app_cfg, &blob.cfg, sizeof(app_config_t));
      return SL_STATUS_OK;
    }
  }

  app_config_reset_defaults();
  return app_config_save();
}

sl_status_t app_config_save(void)
{
  nvm3_cfg_blob_t blob;
  blob.magic = APP_CFG_MAGIC;
  memcpy(&blob.cfg, &g_app_cfg, sizeof(app_config_t));

  Ecode_t err = nvm3_writeData(nvm3_defaultHandle, APP_CFG_NVM3_KEY, &blob, sizeof(blob));
  if (nvm3_repackNeeded(nvm3_defaultHandle)) {
    nvm3_repack(nvm3_defaultHandle);
  }
  return (err == ECODE_NVM3_OK) ? SL_STATUS_OK : SL_STATUS_FAIL;
}
