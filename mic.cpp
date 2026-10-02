#include "mic.h"
#include "config.h"

#if defined(HH_SIM) || MIC_TYPE == MIC_NONE
// ---------------------------------------------------------------------------
namespace mic {
bool fitted() { return MIC_TYPE != MIC_NONE; }
bool begin() { return false; }
int  read(int32_t*, int, uint32_t) { return -1; }
void end() {}
}  // namespace mic

#else
// ---------------------------------------------------------------------------
#include <Arduino.h>
#include <esp_arduino_version.h>

#if ESP_ARDUINO_VERSION_MAJOR >= 3
#include <driver/i2s_std.h>
#include <driver/i2s_pdm.h>

namespace {
i2s_chan_handle_t rx = nullptr;
#if MIC_TYPE == MIC_PDM
int16_t raw16[256];
#else
int32_t raw32[256];
#endif
}

namespace mic {

bool fitted() { return true; }

bool begin()
{
    if (rx) return true;
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.dma_desc_num = 8;               // 8 x 1023 frames = 0.5 s of hardware buffering
    chan.dma_frame_num = 1023;           // (1023 x 4 bytes = 4092, the per-buffer limit)
    if (i2s_new_channel(&chan, nullptr, &rx) != ESP_OK) { rx = nullptr; return false; }

    esp_err_t err;
#if MIC_TYPE == MIC_PDM
    i2s_pdm_rx_config_t cfg = {
        .clk_cfg  = I2S_PDM_RX_CLK_DEFAULT_CONFIG(MIC_SAMPLE_RATE),
        .slot_cfg = I2S_PDM_RX_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .clk = (gpio_num_t)PIN_MIC_PDM_CLK,
            .din = (gpio_num_t)PIN_MIC_PDM_DATA,
            .invert_flags = {.clk_inv = false},
        },
    };
    err = i2s_channel_init_pdm_rx_mode(rx, &cfg);
#else
    i2s_std_config_t cfg = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(MIC_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = (gpio_num_t)PIN_MIC_SCK,
            .ws   = (gpio_num_t)PIN_MIC_WS,
            .dout = I2S_GPIO_UNUSED,
            .din  = (gpio_num_t)PIN_MIC_SD,
            .invert_flags = {.mclk_inv = false, .bclk_inv = false, .ws_inv = false},
        },
    };
    cfg.slot_cfg.slot_mask = MIC_SLOT_RIGHT ? I2S_STD_SLOT_RIGHT : I2S_STD_SLOT_LEFT;   // mic L/R pin: GND = left
    err = i2s_channel_init_std_mode(rx, &cfg);
#endif
    if (err == ESP_OK) err = i2s_channel_enable(rx);
    if (err != ESP_OK) {
        i2s_del_channel(rx);
        rx = nullptr;
        return false;
    }
    return true;
}

int read(int32_t* out, int maxSamples, uint32_t timeoutMs)
{
    if (!rx) return -1;
    if (maxSamples > 256) maxSamples = 256;
    size_t got = 0;
#if MIC_TYPE == MIC_PDM
    if (i2s_channel_read(rx, raw16, maxSamples * 2, &got, pdMS_TO_TICKS(timeoutMs)) != ESP_OK && got == 0) return 0;
    int n = (int)(got / 2);
    for (int i = 0; i < n; i++) out[i] = (int32_t)raw16[i] << 8;
#else
    if (i2s_channel_read(rx, raw32, maxSamples * 4, &got, pdMS_TO_TICKS(timeoutMs)) != ESP_OK && got == 0) return 0;
    int n = (int)(got / 4);
    for (int i = 0; i < n; i++) out[i] = raw32[i] >> 8;           // 24-bit sample, MSB aligned
#endif
    return n;
}

void end()
{
    if (!rx) return;
    i2s_channel_disable(rx);
    i2s_del_channel(rx);
    rx = nullptr;
}

}  // namespace mic

#else   // ---------------------------------------------- core 2.x legacy driver
#include <driver/i2s.h>

namespace {
bool running = false;
#if MIC_TYPE == MIC_PDM
int16_t raw16[256];
#else
int32_t raw32[256];
#endif
}

namespace mic {

bool fitted() { return true; }

bool begin()
{
    if (running) return true;
    i2s_config_t c = {};
#if MIC_TYPE == MIC_PDM
    c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_PDM);
    c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
#else
    c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
    c.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
#endif
    c.sample_rate = MIC_SAMPLE_RATE;
    c.channel_format = MIC_SLOT_RIGHT ? I2S_CHANNEL_FMT_ONLY_RIGHT : I2S_CHANNEL_FMT_ONLY_LEFT;
    c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    c.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    c.dma_buf_count = 8;                 // 8 x 1023 frames = 0.5 s of hardware buffering
    c.dma_buf_len = 1023;
    c.use_apll = false;
    if (i2s_driver_install(I2S_NUM_0, &c, 0, nullptr) != ESP_OK) return false;

    i2s_pin_config_t p = {};
    p.mck_io_num = I2S_PIN_NO_CHANGE;
#if MIC_TYPE == MIC_PDM
    p.bck_io_num = I2S_PIN_NO_CHANGE;
    p.ws_io_num = PIN_MIC_PDM_CLK;
    p.data_in_num = PIN_MIC_PDM_DATA;
#else
    p.bck_io_num = PIN_MIC_SCK;
    p.ws_io_num = PIN_MIC_WS;
    p.data_in_num = PIN_MIC_SD;
#endif
    p.data_out_num = I2S_PIN_NO_CHANGE;
    if (i2s_set_pin(I2S_NUM_0, &p) != ESP_OK) {
        i2s_driver_uninstall(I2S_NUM_0);
        return false;
    }
    i2s_zero_dma_buffer(I2S_NUM_0);
    running = true;
    return true;
}

int read(int32_t* out, int maxSamples, uint32_t timeoutMs)
{
    if (!running) return -1;
    if (maxSamples > 256) maxSamples = 256;
    size_t got = 0;
#if MIC_TYPE == MIC_PDM
    i2s_read(I2S_NUM_0, raw16, maxSamples * 2, &got, pdMS_TO_TICKS(timeoutMs));
    int n = (int)(got / 2);
    for (int i = 0; i < n; i++) out[i] = (int32_t)raw16[i] << 8;
#else
    i2s_read(I2S_NUM_0, raw32, maxSamples * 4, &got, pdMS_TO_TICKS(timeoutMs));
    int n = (int)(got / 4);
    for (int i = 0; i < n; i++) out[i] = raw32[i] >> 8;
#endif
    return n;
}

void end()
{
    if (!running) return;
    i2s_driver_uninstall(I2S_NUM_0);
    running = false;
}

}  // namespace mic
#endif  // core version
#endif  // MIC_TYPE
