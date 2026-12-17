#include "DFS.h"

#include "esp_pm.h"
#include "esp_log.h"
#include "sdkconfig.h"

#if !CONFIG_PM_ENABLE
#error "EMG power management requires CONFIG_PM_ENABLE."
#endif

static const char *TAG = "DFS";

#if CONFIG_EMG_PM_AUTO
static constexpr int CPU_FREQ_LOW_MHZ = 80;
static constexpr int CPU_FREQ_HIGH_MHZ = 160;
static const char *MODE = "AUTO_DFS";
#elif CONFIG_EMG_PM_FIXED_160
static constexpr int CPU_FREQ_LOW_MHZ = 160;
static constexpr int CPU_FREQ_HIGH_MHZ = 160;
static const char *MODE = "FIXED_160";
#elif CONFIG_EMG_PM_FIXED_80
static constexpr int CPU_FREQ_LOW_MHZ = 80;
static constexpr int CPU_FREQ_HIGH_MHZ = 80;
static const char *MODE = "FIXED_80";
#else
#error "Select an EMG Power Management mode in menuconfig."
#endif


esp_err_t initDFS()
{
    // FreeRTOS/driver locks manage performance; the EMG sampling path is unchanged.
    esp_pm_config_t pmConfig = {};

    pmConfig.max_freq_mhz = CPU_FREQ_HIGH_MHZ;
    pmConfig.min_freq_mhz = CPU_FREQ_LOW_MHZ;
    pmConfig.light_sleep_enable = false;

    esp_err_t ret = esp_pm_configure(&pmConfig);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "DFS configuration failed: %s",
                 esp_err_to_name(ret));
        return ret;
    }

    esp_pm_config_t actual = {};
    ret = esp_pm_get_configuration(&actual);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Power configuration readback failed: %s",
                 esp_err_to_name(ret));
        return ret;
    }

    if (actual.min_freq_mhz != pmConfig.min_freq_mhz ||
        actual.max_freq_mhz != pmConfig.max_freq_mhz ||
        actual.light_sleep_enable != pmConfig.light_sleep_enable) {
        ESP_LOGE(TAG, "Power configuration readback mismatch");
        return ESP_ERR_INVALID_STATE;
    }

    // Configured limits, not a measurement of frequency residency or energy.
    ESP_LOGI(TAG, "Power mode=%s | configured CPU=%d-%d MHz | light sleep=OFF",
             MODE, actual.min_freq_mhz, actual.max_freq_mhz);

    return ESP_OK;
}
