// albion/rgb_matrix_user_rp.inc — 自作 LED エフェクト（RP2040 版だけ）
//
// ALBION_LR_REACTIVE: ふだんは消灯。押したキーが光ってゆっくり消える。
//   左手側は選んだ色、右手側は反対の色（色相を半周ずらす）で光る。
RGB_MATRIX_EFFECT(ALBION_LR_REACTIVE)

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS
static bool ALBION_LR_REACTIVE(effect_params_t *params)
{
  RGB_MATRIX_USE_LIMITS(led_min, led_max);
  uint16_t max_tick = 65535 / qadd8(rgb_matrix_config.speed, 1);
  for (uint8_t i = led_min; i < led_max; i++) {
    RGB_MATRIX_TEST_LED_FLAGS();
    uint16_t tick = max_tick;
    for (int8_t j = g_last_hit_tracker.count - 1; j >= 0; j--) {
      if (g_last_hit_tracker.index[j] == i && g_last_hit_tracker.tick[j] < tick) {
        tick = g_last_hit_tracker.tick[j];
        break;
      }
    }
    uint16_t offset = scale16by8(tick, qadd8(rgb_matrix_config.speed, 1));
    HSV      hsv    = rgb_matrix_config.hsv;
    if (g_led_config.point[i].x >= 112) hsv.h += 128;
    hsv.v   = scale8(255 - (offset > 255 ? 255 : offset), hsv.v);
    RGB rgb = rgb_matrix_hsv_to_rgb(hsv);
    rgb_matrix_set_color(i, rgb.r, rgb.g, rgb.b);
  }
  return rgb_matrix_check_finished_leds(led_max);
}
#endif
