/*
 * ESP-NOW button and LED demo for two ESP32-C3 boards.
 *
 * Both boards run this same firmware. Pressing the button on one board sends
 * "toggle" over ESP-NOW, and the other board toggles its LED. The first
 * message goes out as a broadcast; once a board hears from the other one, it
 * adds it as a peer and sends to its MAC address from then on.
 */
#include <string.h>
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_now.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "nvs_flash.h"

#define BUTTON_GPIO GPIO_NUM_4
#define LED_GPIO    GPIO_NUM_5
#define MESSAGE     "toggle"

static const char *TAG = "espnow-demo";

static uint8_t peer_mac[ESP_NOW_ETH_ALEN] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};

typedef struct {
    uint8_t src_mac[ESP_NOW_ETH_ALEN];
    bool is_toggle;
} rx_event_t;

static QueueHandle_t rx_queue;

/* Runs in the Wi-Fi task: copy what we need and let the main loop do the work. */
static void on_receive(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    rx_event_t event = {
        .is_toggle = len == strlen(MESSAGE) && memcmp(data, MESSAGE, len) == 0,
    };
    memcpy(event.src_mac, info->src_addr, ESP_NOW_ETH_ALEN);
    xQueueSend(rx_queue, &event, 0);
}

static void add_peer(const uint8_t *mac)
{
    esp_now_peer_info_t peer = {.channel = 0, .ifidx = WIFI_IF_STA, .encrypt = false};
    memcpy(peer.peer_addr, mac, ESP_NOW_ETH_ALEN);
    ESP_ERROR_CHECK(esp_now_add_peer(&peer));
}

static void espnow_init(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_receive));
    add_peer(peer_mac); /* the broadcast address, until we learn the other board's */
}

void app_main(void)
{
    gpio_config_t button = {
        .pin_bit_mask = BIT64(BUTTON_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&button));
    gpio_reset_pin(LED_GPIO);
    gpio_set_direction(LED_GPIO, GPIO_MODE_OUTPUT);

    rx_queue = xQueueCreate(8, sizeof(rx_event_t));
    espnow_init();

    uint8_t my_mac[6];
    esp_read_mac(my_mac, ESP_MAC_WIFI_STA);
    ESP_LOGI(TAG, "Ready, my MAC is " MACSTR, MAC2STR(my_mac));

    bool led_on = false;
    int last_button = 1;
    while (true) {
        /* Waiting on the queue for 20 ms doubles as the button's polling period and debounce. */
        rx_event_t event;
        if (xQueueReceive(rx_queue, &event, pdMS_TO_TICKS(20))) {
            if (!event.is_toggle) {
                continue;
            }
            led_on = !led_on;
            gpio_set_level(LED_GPIO, led_on);
            ESP_LOGI(TAG, "Received toggle from " MACSTR ", LED %s", MAC2STR(event.src_mac),
                     led_on ? "on" : "off");
            if (!esp_now_is_peer_exist(event.src_mac)) {
                add_peer(event.src_mac);
                memcpy(peer_mac, event.src_mac, ESP_NOW_ETH_ALEN);
                ESP_LOGI(TAG, "Found peer " MACSTR ", sending to it from now on", MAC2STR(peer_mac));
            }
        }

        int button_level = gpio_get_level(BUTTON_GPIO);
        if (last_button == 1 && button_level == 0) {
            esp_err_t err = esp_now_send(peer_mac, (const uint8_t *)MESSAGE, strlen(MESSAGE));
            ESP_LOGI(TAG, "Sent toggle to " MACSTR ": %s", MAC2STR(peer_mac), esp_err_to_name(err));
        }
        last_button = button_level;
    }
}
