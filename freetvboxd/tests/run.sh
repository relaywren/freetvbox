#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
out=${TEST_OUT:-build/tests}
cflags=${TEST_CFLAGS:-}
tests=
settings_sources="freetvboxd/settings.c freetvboxd/durable_file.c freetvboxd/durable_save.c \
  freetvboxd/monotonic.c ui/ui_title_text.c ui/ui_radio_rules.c ui/ui_pip_rules.c \
  freetvboxd/no_use.c freetvboxd/recording_rules.c freetvboxd/timeshift_rules.c \
  ui/ui_playback_rules.c"
player_parts="freetvboxd/vendor_call_log.c freetvboxd/player_wishes.c freetvboxd/monotonic.c \
  freetvboxd/growing_recording.c freetvboxd/sha256.c freetvboxd/tuner_layout.c"

main() {
  mkdir -p $out build/tests
  rm -rf $out/timeshift && mkdir -p $out/timeshift
  ./freetvbox-games/embed-board-art.sh > /dev/null
  ./ui/embed-fonts.sh > /dev/null
  command -v node > /dev/null &&
    node freetvboxd/tests/make-update-fixtures.mjs $out/game_art_kit_fixture.h
  command -v node > /dev/null && node tools/game-music.mjs --c $out/game_music.c > /dev/null
  check_vendor_calls
  compile_tests
  wait_for_builds
  run_tests
  run_watchdog_test
  run_32_bit_clock_tests
}

check_vendor_calls() {
  local found
  found=$(grep -nE '(^|[^a-z_])ymm_stream_[a-zA-Z]+ *\(' freetvboxd/*.c freetvboxd/*.h ui/*.c ui/*.h |
    grep -v '^freetvboxd/vendor_player\.c:' || :)
  [ -z "$found" ] && return
  echo "$found"
  echo "vendor player: only freetvboxd/vendor_player.c may make these calls"
  exit 1
}

compile_tests() {
  compile guide_history_test -Ifreetvboxd -Iui freetvboxd/tests/guide_history_test.c \
    freetvboxd/guide_store.c ui/ui_ratings.c freetvboxd/cjson/cJSON.c
  compile png_picture_test -Ifreetvboxd freetvboxd/tests/png_picture_test.c \
    freetvboxd/png_picture.c freetvboxd/lodepng/lodepng.c
  compile imagery_test -Ifreetvboxd -Iui freetvboxd/tests/imagery_test.c freetvboxd/logo_cache.c \
    freetvboxd/freeview.c freetvboxd/picture.c freetvboxd/cjson/cJSON.c
  compile subtitles_test -Ifreetvboxd freetvboxd/tests/subtitles_test.c freetvboxd/teletext.c \
    freetvboxd/cue_store.c freetvboxd/ts_tracks.c
  compile captions_tuner_test -Ifreetvboxd -Iui freetvboxd/tests/captions_tuner_test.c \
    freetvboxd/teletext.c freetvboxd/cue_store.c freetvboxd/subtitle_list.c \
    freetvboxd/large_file.c -lpthread
  compile sensors_test -Ifreetvboxd -Iui freetvboxd/tests/sensors_test.c \
    freetvboxd/sensor_readings.c freetvboxd/temperature_history.c ui/ui_health.c \
    freetvboxd/cjson/cJSON.c -lm
  compile link_resets_test -Ifreetvboxd freetvboxd/tests/link_resets_test.c \
    freetvboxd/link_resets.c freetvboxd/durable_file.c
  compile recording_damage_test -Ifreetvboxd freetvboxd/tests/recording_damage_test.c \
    freetvboxd/cjson/cJSON.c
  compile failed_recordings_test -Ifreetvboxd freetvboxd/tests/failed_recordings_test.c \
    freetvboxd/failed_recordings.c freetvboxd/durable_file.c freetvboxd/cjson/cJSON.c
  compile next_airing_search_test -Ifreetvboxd -Iui freetvboxd/tests/next_airing_search_test.c \
    freetvboxd/next_airing_search.c -lpthread
  compile next_airing_test -Ifreetvboxd -Iui freetvboxd/tests/next_airing_test.c \
    freetvboxd/next_airing.c freetvboxd/recorded_episodes.c freetvboxd/durable_file.c \
    freetvboxd/cjson/cJSON.c
  compile signal_table_test -Ifreetvboxd -Iui freetvboxd/tests/signal_table_test.c \
    freetvboxd/signal_table.c freetvboxd/ts_errors.c
  compile signal_check_test -Ifreetvboxd -Iui freetvboxd/tests/signal_check_test.c \
    freetvboxd/signal_check.c freetvboxd/signal_table.c freetvboxd/pace.c freetvboxd/monotonic.c \
    freetvboxd/channel_scan_rules.c ui/ui_health.c freetvboxd/cjson/cJSON.c -lpthread -lm
  compile lock_gate_test -Ifreetvboxd freetvboxd/tests/lock_gate_test.c freetvboxd/lock_gate.c \
    freetvboxd/pace.c
  compile copy_protection_test -Ifreetvboxd freetvboxd/tests/copy_protection_test.c \
    freetvboxd/copy_protection.c
  compile input_shape_test -Ifreetvboxd -Iui freetvboxd/tests/input_shape_test.c \
    freetvboxd/input_shape.c freetvboxd/remote.c freetvboxd/monotonic.c -lpthread
  compile fetch_keymap_test -Ifreetvboxd -Iui freetvboxd/tests/fetch_keymap_test.c \
    freetvboxd/fetch_keymap.c freetvboxd/remote.c freetvboxd/monotonic.c -lpthread
  compile maker_places_test -Ifreetvboxd freetvboxd/tests/maker_places_test.c \
    freetvboxd/maker_places.c freetvboxd/maker_code.c
  compile maker_features_test -Ifreetvboxd freetvboxd/tests/maker_features_test.c \
    freetvboxd/maker_features.c freetvboxd/maker_places.c freetvboxd/maker_code.c \
    freetvboxd/nexus_sizes.c freetvboxd/struct_size.c freetvboxd/bsa_sizes.c -lpthread
  compile tuner_layout_test -Ifreetvboxd freetvboxd/tests/tuner_layout_test.c \
    freetvboxd/tuner_layout.c
  compile lock_search_test -Ifreetvboxd freetvboxd/tests/lock_search_test.c \
    freetvboxd/lock_search.c -lpthread
  compile child_output_test -Ifreetvboxd freetvboxd/tests/child_output_test.c \
    freetvboxd/child_output.c freetvboxd/monotonic.c -lpthread
  compile speed_test_rules_test -Ifreetvboxd -Iui freetvboxd/tests/speed_test_rules_test.c \
    freetvboxd/speed_test_rules.c -lm
  compile update_test -Ifreetvboxd freetvboxd/tests/update_test.c freetvboxd/update_manifest.c \
    freetvboxd/update_window.c freetvboxd/sha256.c freetvboxd/ed25519.c \
    freetvboxd/kit_manifest.c freetvboxd/cjson/cJSON.c
  compile update_standby_test -Ifreetvboxd -Iui freetvboxd/tests/update_standby_test.c \
    freetvboxd/durable_file.c freetvboxd/update_manifest.c freetvboxd/update_window.c \
    freetvboxd/sha256.c freetvboxd/ed25519.c freetvboxd/kit_manifest.c \
    freetvboxd/cjson/cJSON.c freetvboxd/disk_flush.c freetvboxd/monotonic.c \
    -lpthread
  compile kit_test -DKIT_CLOCK_WAIT_SECONDS=2 -DKIT_CLOCK_POLL_SECONDS=1 -Ifreetvboxd \
    freetvboxd/tests/kit_test.c freetvboxd/kit.c freetvboxd/kit_manifest.c \
    freetvboxd/update_manifest.c freetvboxd/sha256.c freetvboxd/ed25519.c \
    freetvboxd/cjson/cJSON.c freetvboxd/disk_flush.c freetvboxd/monotonic.c \
    -lpthread
  compile welcome_video_test -Ifreetvboxd -Iui freetvboxd/tests/welcome_video_test.c \
    freetvboxd/welcome_video_rules.c
  compile installer_computer_test -Ifreetvboxd freetvboxd/tests/installer_computer_test.c \
    freetvboxd/installer_computer.c
  compile install_hold_test -Ifreetvboxd freetvboxd/tests/install_hold_test.c \
    freetvboxd/install_hold.c
  compile present_timing_test -Ifreetvboxd freetvboxd/tests/present_timing_test.c \
    freetvboxd/present_timing.c
  compile remote_test -DREMOTE_RELEARN_CANCEL_SECONDS=2 -Ifreetvboxd -Iui \
    freetvboxd/tests/remote_test.c freetvboxd/remote.c freetvboxd/monotonic.c -lpthread
  compile bluetooth_test -Ifreetvboxd -Iui freetvboxd/tests/bluetooth_test.c freetvboxd/bluetooth.c \
    freetvboxd/bt_bond.c freetvboxd/bt_keymap.c freetvboxd/bt_connect_scan.c \
    freetvboxd/bt_gatt_cache.c freetvboxd/sha256.c freetvboxd/key_dedupe.c freetvboxd/remote.c \
    freetvboxd/monotonic.c -lpthread
  compile bt_device_kind_test -Ifreetvboxd freetvboxd/tests/bt_device_kind_test.c \
    freetvboxd/bt_device_kind.c
  compile bt_pairing_test -Ifreetvboxd/tests/linux_headers -Ifreetvboxd -Iui \
    freetvboxd/tests/bt_pairing_test.c freetvboxd/bt_hid_device.c freetvboxd/bt_pad.c \
    freetvboxd/bt_pad_report.c freetvboxd/bt_bond.c freetvboxd/bt_keymap.c \
    freetvboxd/bt_connect_scan.c freetvboxd/sha256.c freetvboxd/bt_gatt_cache.c \
    freetvboxd/bt_device_kind.c freetvboxd/remote.c freetvboxd/voice_clip.c \
    freetvboxd/voice_sbc.c freetvboxd/voice_link.c freetvboxd/voice_press.c \
    freetvboxd/disk_flush.c freetvboxd/monotonic.c -lpthread
  compile bt_pad_test -Ifreetvboxd freetvboxd/tests/bt_pad_test.c freetvboxd/bt_pad_report.c
  compile guide_grab_test -Ifreetvboxd freetvboxd/tests/guide_grab_test.c freetvboxd/guide_grab.c \
    freetvboxd/cjson/cJSON.c
  compile outside_stream_test -Ifreetvboxd freetvboxd/tests/outside_stream_test.c \
    freetvboxd/outside_stream.c freetvboxd/outside_stream_rules.c freetvboxd/guide_grab.c \
    freetvboxd/recording_sharing.c freetvboxd/cjson/cJSON.c -lpthread
  compile outside_stream_rules_test -Ifreetvboxd freetvboxd/tests/outside_stream_rules_test.c \
    freetvboxd/outside_stream_rules.c freetvboxd/guide_grab.c freetvboxd/cjson/cJSON.c
  compile output_format_test -Ifreetvboxd -Iui freetvboxd/tests/output_format_test.c \
    freetvboxd/output_format.c
  compile display_output_test '-DPICTURE_REST_SWITCH="/dev/null"' -Ifreetvboxd -Iui freetvboxd/tests/display_output_test.c \
    freetvboxd/display_output.c freetvboxd/output_format.c -lpthread
  compile picture_shape_test -Ifreetvboxd -Iui freetvboxd/tests/picture_shape_test.c \
    freetvboxd/picture_shape_rules.c
  compile boot_cause_test -Ifreetvboxd freetvboxd/tests/boot_cause_test.c freetvboxd/boot_cause.c \
    freetvboxd/disk_flush.c freetvboxd/monotonic.c -lpthread
  compile board_switch_test -Ifreetvboxd freetvboxd/tests/board_switch_test.c \
    freetvboxd/board_switch.c
  compile cec_test -Ifreetvboxd -Iui freetvboxd/tests/cec_test.c freetvboxd/cec_messages.c \
    freetvboxd/bt_keymap.c freetvboxd/remote.c freetvboxd/monotonic.c -lpthread
  compile cec_outbox_test -Ifreetvboxd -Iui freetvboxd/tests/cec_outbox_test.c \
    freetvboxd/cec_messages.c freetvboxd/bt_keymap.c freetvboxd/remote.c \
    freetvboxd/monotonic.c freetvboxd/tv_ask_plan.c freetvboxd/tv_follow.c \
    freetvboxd/tv_power_report.c -lpthread
  compile voice_sbc_test -Ifreetvboxd freetvboxd/tests/voice_sbc_test.c freetvboxd/voice_sbc.c \
    freetvboxd/sha256.c
  compile voice_clip_test -Ifreetvboxd freetvboxd/tests/voice_clip_test.c freetvboxd/voice_clip.c \
    freetvboxd/voice_sbc.c
  compile voice_press_test -Ifreetvboxd freetvboxd/tests/voice_press_test.c \
    freetvboxd/voice_press.c
  compile voice_intent_test -Ifreetvboxd -Iui freetvboxd/tests/voice_intent_test.c \
    freetvboxd/voice_intent.c
  compile ad_breaks_test -Ifreetvboxd freetvboxd/tests/ad_breaks_test.c freetvboxd/ad_breaks.c \
    freetvboxd/ad_scan_rules.c -lm
  compile recording_pictures_file_test -Ifreetvboxd freetvboxd/tests/recording_pictures_file_test.c \
    freetvboxd/recording_pictures_file.c freetvboxd/recording_pictures_rules.c
  compile recording_pictures_test "-DPICTURES_TEST_FOLDER=\"$out/recording-pictures\"" \
    "-DRECORDING_PICTURES_DIRECTORY=\"$out/recording-pictures/data\"" \
    "-DRECORDING_PICTURES_OFF_SWITCH=\"$out/recording-pictures/off\"" \
    "-DRECORDING_PICTURES_ROOT=\"$out/recording-pictures\"" \
    "-DRECORDING_PICTURES_RUNNER=\"$out/recording-pictures/maker\"" \
    -Ifreetvboxd -Iui -Ifreetvbox-games freetvboxd/tests/recording_pictures_test.c \
    freetvboxd/recording_pictures.c freetvboxd/recording_pictures_reader.c \
    freetvboxd/recording_pictures_file.c freetvboxd/recording_pictures_rules.c \
    freetvboxd/child_limits.c freetvboxd/large_file.c freetvboxd/sha256.c freetvboxd/monotonic.c \
    freetvbox-games/jpeg_decode.c -lpthread
  compile favourites_test -Ifreetvboxd -Iui freetvboxd/tests/favourites_test.c \
    freetvboxd/favourites.c
  own_streams="freetvboxd/own_streams.c freetvboxd/own_stream_rules.c freetvboxd/durable_file.c \
    freetvboxd/cjson/cJSON.c"
  agent_access="freetvboxd/agent_access.c freetvboxd/sha256.c ui/ui_agent_rules.c ui/ui_title_text.c"
  compile agent_rules_test -Ifreetvboxd -Iui freetvboxd/tests/agent_rules_test.c \
    ui/ui_agent_rules.c ui/ui_title_text.c
  compile agent_access_test -Ifreetvboxd -Iui freetvboxd/tests/agent_access_test.c $agent_access \
    -lpthread
  compile agent_access_disk_test -Ifreetvboxd -Iui freetvboxd/tests/agent_access_disk_test.c \
    freetvboxd/sha256.c ui/ui_agent_rules.c ui/ui_title_text.c -lpthread
  compile agent_api_test -Ifreetvboxd -Iui freetvboxd/tests/agent_api_test.c $agent_access \
    freetvboxd/agent_api.c freetvboxd/media_files.c freetvboxd/cjson/cJSON.c -lpthread
  compile agent_standby_test -Ifreetvboxd freetvboxd/tests/agent_standby_test.c \
    freetvboxd/agent_standby.c
  compile box_only_test -Ifreetvboxd -Iui freetvboxd/tests/box_only_test.c freetvboxd/box_only.c
  compile own_stream_rules_test -Ifreetvboxd freetvboxd/tests/own_stream_rules_test.c \
    freetvboxd/own_stream_rules.c
  compile own_stream_retry_test -Ifreetvboxd freetvboxd/tests/own_stream_retry_test.c \
    freetvboxd/own_stream_retry.c
  compile own_streams_test -Ifreetvboxd -Iui freetvboxd/tests/own_streams_test.c $own_streams \
    freetvboxd/favourites.c freetvboxd/hidden_channels.c freetvboxd/parental.c \
    ui/ui_parental_rules.c -lpthread -lm
  compile open_pace_test -Ifreetvbox-media freetvbox-media/tests/open_pace_test.c \
    freetvbox-media/open_pace.c
  compile own_streams_api_test -Ifreetvboxd -Iui freetvboxd/tests/own_streams_api_test.c \
    $own_streams freetvboxd/own_streams_api.c freetvboxd/own_stream_check.c \
    freetvboxd/own_stream_facts.c freetvboxd/own_stream_session.c \
    freetvboxd/own_stream_player.c freetvboxd/own_stream_retry.c freetvboxd/monotonic.c \
    freetvboxd/player_connection.c -lpthread -lm
  compile channel_list_test -Ifreetvboxd -Iui freetvboxd/tests/channel_list_test.c \
    freetvboxd/channel_list.c freetvboxd/durable_file.c
  compile hidden_channels_test -Ifreetvboxd -Iui freetvboxd/tests/hidden_channels_test.c \
    freetvboxd/hidden_channels.c -lpthread
  compile nexus_spike_plan_test -Ifreetvboxd freetvboxd/tests/nexus_spike_plan_test.c \
    freetvboxd/nexus_spike_plan.c -lm
  compile reminders_test -Ifreetvboxd -Iui freetvboxd/tests/reminders_test.c freetvboxd/reminders.c
  compile frame_times_test -Ifreetvboxd freetvboxd/tests/frame_times_test.c freetvboxd/frame_times.c
  compile panel_frames_test -Ifreetvboxd freetvboxd/tests/panel_frames_test.c \
    freetvboxd/panel_frames.c
  compile sprite_core_test -Ifreetvbox-games freetvbox-games/tests/sprite_core_test.c \
    freetvbox-games/sprite_core.c freetvbox-games/sprite_sheet.c -lm
  compile racer_shadow_test -Ifreetvbox-games freetvbox-games/tests/racer_shadow_test.c \
    freetvbox-games/racer_shadow.c freetvbox-games/sprite_core.c -lm
  compile game_place_test -Ifreetvbox-games -Ifreetvboxd -Iui \
    freetvbox-games/tests/game_place_test.c freetvboxd/game_place.c freetvboxd/game_files.c \
    freetvboxd/sound_ring.c -lpthread
  compile game_session_sound_test -Ifreetvboxd -Iui \
    freetvboxd/tests/game_session_sound_test.c freetvboxd/game_session.c freetvboxd/game_place.c \
    freetvboxd/game_files.c freetvboxd/game_screen.c freetvboxd/games_runner.c \
    freetvboxd/child_limits.c freetvboxd/apart.c freetvboxd/sha256.c freetvboxd/disk_flush.c \
    freetvboxd/monotonic.c -lpthread -lm
  compile snake_board_test -Ifreetvbox-games -Iui freetvbox-games/tests/snake_board_test.c \
    freetvbox-games/snake_board.c freetvbox-games/board_field.c freetvbox-games/sprite_core.c \
    freetvbox-games/sprite_sheet.c freetvbox-games/jpeg_decode.c ui/ui_snake_rules.c \
    ui/ui_game_difficulty.c \
    ui/ui_snake_gems.c ui/ui_snake_chomp.c ui/ui_snake_bumper.c ui/ui_snake_fence.c -lm -lpthread
  compile board_art_test -Ifreetvbox-games -Ifreetvboxd -Iui -Ibuild/generated \
    freetvbox-games/tests/board_art_test.c freetvbox-games/board_art.c \
    freetvboxd/game_art_pack_files.c freetvboxd/sha256.c build/generated/game_art_pack_table.c \
    build/generated/board_art_files.c ui/ui_racer_look.c
  compile racer_art_test -Ifreetvbox-games -Ifreetvboxd -Iui -Ibuild/generated \
    freetvbox-games/tests/racer_art_test.c freetvbox-games/sprite_core.c \
    freetvbox-games/sprite_sheet.c freetvbox-games/jpeg_decode.c freetvbox-games/board_art.c \
    freetvboxd/game_art_pack_files.c freetvboxd/sha256.c build/generated/game_art_pack_table.c \
    build/generated/board_art_files.c ui/ui_racer_look.c -lm
  compile racer_hud_test -Ifreetvbox-games -Ifreetvboxd -Iui -Ibuild/generated \
    freetvbox-games/tests/racer_hud_test.c freetvbox-games/racer_board.c \
    freetvbox-games/racer_objects.c freetvbox-games/racer_ground.c freetvbox-games/racer_effects.c \
    freetvbox-games/racer_shadow.c freetvbox-games/racer_damage.c freetvbox-games/racer_paint.c \
    freetvbox-games/racer_traffic.c \
    freetvbox-games/board_text.c build/generated/fonts.c freetvbox-games/sprite_core.c \
    freetvbox-games/sprite_sheet.c freetvbox-games/jpeg_decode.c ui/ui_racer_rules.c \
    ui/ui_game_difficulty.c ui/ui_racer_look.c freetvbox-games/board_art.c \
    freetvboxd/game_art_pack_files.c freetvboxd/sha256.c build/generated/game_art_pack_table.c \
    build/generated/board_art_files.c -lm -lpthread
  compile racer_damage_test -Ifreetvbox-games -Ifreetvboxd -Iui -Ibuild/generated \
    freetvbox-games/tests/racer_damage_test.c freetvbox-games/racer_board.c \
    freetvbox-games/racer_objects.c freetvbox-games/racer_ground.c freetvbox-games/racer_effects.c \
    freetvbox-games/racer_shadow.c freetvbox-games/racer_damage.c freetvbox-games/racer_paint.c \
    freetvbox-games/racer_traffic.c \
    freetvbox-games/board_text.c build/generated/fonts.c freetvbox-games/sprite_core.c \
    freetvbox-games/sprite_sheet.c freetvbox-games/jpeg_decode.c ui/ui_racer_rules.c \
    ui/ui_game_difficulty.c ui/ui_racer_look.c freetvbox-games/board_art.c \
    freetvboxd/game_art_pack_files.c freetvboxd/sha256.c build/generated/game_art_pack_table.c \
    build/generated/board_art_files.c -lm -lpthread
  compile sleep_timer_test -Ifreetvboxd -Iui freetvboxd/tests/sleep_timer_test.c \
    freetvboxd/sleep_timer.c
  compile disk_notice_test -Ifreetvboxd -Iui freetvboxd/tests/disk_notice_test.c \
    freetvboxd/disk_notice.c ui/ui_health.c -lm
  compile auto_delete_test -Ifreetvboxd -Iui freetvboxd/tests/auto_delete_test.c \
    freetvboxd/auto_delete.c
  compile deleted_recordings_test -Ifreetvboxd -Iui freetvboxd/tests/deleted_recordings_test.c \
    freetvboxd/deleted_recordings.c
  compile recording_pins_test -Ifreetvboxd -Iui freetvboxd/tests/recording_pins_test.c \
    freetvboxd/recording_pins.c
  compile recording_state_test -DDELETED_PURGE_GAP_SECONDS=1 -Ifreetvboxd -Iui \
    freetvboxd/tests/recording_state_test.c freetvboxd/recording_state.c \
    freetvboxd/deleted_recordings.c freetvboxd/deleted_api.c freetvboxd/recording_pins.c \
    freetvboxd/durable_file.c \
    freetvboxd/watch_progress.c freetvboxd/cjson/cJSON.c -lpthread
  compile tvh_recordings_test -include freetvboxd/tests/test_port.h -Ifreetvboxd -Iui \
    freetvboxd/tests/tvh_recordings_test.c freetvboxd/tvh.c freetvboxd/tvh_streams.c \
    freetvboxd/ts_tracks.c freetvboxd/monotonic.c ui/ui_up_next_rules.c ui/ui_ratings.c freetvboxd/cjson/cJSON.c -lpthread
  compile low_space_test -Ifreetvboxd -Iui freetvboxd/tests/low_space_test.c freetvboxd/low_space.c \
    freetvboxd/durable_save.c freetvboxd/durable_file.c freetvboxd/monotonic.c -lpthread
  compile watch_progress_test -Ifreetvboxd freetvboxd/tests/watch_progress_test.c \
    freetvboxd/watch_progress.c
  compile recorder_question_test -Ifreetvboxd freetvboxd/tests/recorder_question_test.c \
    freetvboxd/recorder_question.c freetvboxd/monotonic.c -lpthread
  compile open_files_test -Ifreetvboxd freetvboxd/tests/open_files_test.c freetvboxd/open_files.c
  compile channel_scan_rules_test -Ifreetvboxd -Iui freetvboxd/tests/channel_scan_rules_test.c \
    freetvboxd/channel_scan_rules.c ui/ui_health.c -lm
  compile channel_scan_weak_test -Ifreetvboxd -Iui -DCHANNEL_SCAN_TUNER_WAIT_SECONDS=1 \
    freetvboxd/tests/channel_scan_weak_test.c freetvboxd/channel_scan_weak.c \
    freetvboxd/channel_scan_signal.c freetvboxd/channel_scan_rules.c freetvboxd/durable_file.c \
    ui/ui_health.c -lpthread -lm
  compile games_rules_test -Iui freetvboxd/tests/games_rules_test.c ui/ui_snake_rules.c \
    ui/ui_game_difficulty.c \
    ui/ui_snake_gems.c ui/ui_snake_fence.c \
    ui/ui_tennis_rules.c ui/ui_bricks_rules.c ui/ui_runner_rules.c ui/ui_golf_rules.c \
    ui/ui_racer_rules.c ui/ui_hold_rules.c -lm
  compile wrap_rules_test -Iui freetvboxd/tests/wrap_rules_test.c ui/ui_wrap_rules.c
  compile seek_picture_rules_test -Iui freetvboxd/tests/seek_picture_rules_test.c \
    ui/ui_seek_picture_rules.c
  compile player_tempo_test -DPLAYBACK_TEMPO_SWITCHED_ON=1 -Ifreetvboxd -Iui \
    freetvboxd/tests/player_tempo_test.c freetvboxd/tests/player_stubs.c \
    freetvboxd/surround_sound.c freetvboxd/playback_tempo.c freetvboxd/playback_tempo_rules.c \
    freetvboxd/tests/maker_pretend.c freetvboxd/maker_places.c freetvboxd/maker_code.c \
    freetvboxd/timeshift_rules.c $player_parts -lpthread
  compile film_pause_test -DPLAYBACK_TEMPO_SWITCHED_ON=1 -Ifreetvboxd -Iui \
    freetvboxd/tests/film_pause_test.c freetvboxd/tests/player_stubs.c \
    freetvboxd/surround_sound.c freetvboxd/playback_tempo.c freetvboxd/playback_tempo_rules.c \
    freetvboxd/tests/maker_pretend.c freetvboxd/maker_places.c freetvboxd/maker_code.c \
    freetvboxd/timeshift_rules.c $player_parts -lpthread
  compile live_pause_test -DPLAYBACK_TEMPO_SWITCHED_ON=1 -Ifreetvboxd -Iui \
    freetvboxd/tests/live_pause_test.c freetvboxd/tests/player_stubs.c \
    freetvboxd/surround_sound.c freetvboxd/playback_tempo.c freetvboxd/playback_tempo_rules.c \
    freetvboxd/tests/maker_pretend.c freetvboxd/maker_places.c freetvboxd/maker_code.c \
    freetvboxd/timeshift_rules.c $player_parts -lpthread
  compile player_orders_test -include freetvboxd/tests/pretend_time.h \
    -DPLAYBACK_TEMPO_SWITCHED_ON=1 -Ifreetvboxd -Iui freetvboxd/tests/player_orders_test.c \
    freetvboxd/tests/pretend_player.c freetvboxd/tests/pretend_time.c \
    freetvboxd/tests/player_stubs.c freetvboxd/player.c freetvboxd/vendor_player.c \
    freetvboxd/own_stream_player.c freetvboxd/own_stream_retry.c freetvboxd/pip_rules.c \
    freetvboxd/surround_sound.c freetvboxd/playback_tempo.c freetvboxd/playback_tempo_rules.c \
    freetvboxd/tests/maker_pretend.c freetvboxd/maker_places.c freetvboxd/maker_code.c \
    freetvboxd/timeshift_rules.c $player_parts -lpthread
  compile player_place_test -include freetvboxd/tests/pretend_time.h \
    -DPLAYBACK_TEMPO_SWITCHED_ON=1 -Ifreetvboxd -Iui freetvboxd/tests/player_place_test.c \
    freetvboxd/tests/pretend_player.c freetvboxd/tests/pretend_time.c \
    freetvboxd/tests/player_stubs.c freetvboxd/player.c freetvboxd/vendor_player.c \
    freetvboxd/own_stream_player.c freetvboxd/own_stream_retry.c freetvboxd/pip_rules.c \
    freetvboxd/surround_sound.c freetvboxd/playback_tempo.c freetvboxd/playback_tempo_rules.c \
    freetvboxd/tests/maker_pretend.c freetvboxd/maker_places.c freetvboxd/maker_code.c \
    freetvboxd/timeshift_rules.c $player_parts -lpthread
  compile player_growing_test -include freetvboxd/tests/pretend_time.h \
    -DPLAYBACK_TEMPO_SWITCHED_ON=1 -Ifreetvboxd -Iui freetvboxd/tests/player_growing_test.c \
    freetvboxd/tests/pretend_player.c freetvboxd/tests/pretend_time.c \
    freetvboxd/tests/player_stubs.c freetvboxd/player.c freetvboxd/vendor_player.c \
    freetvboxd/own_stream_player.c freetvboxd/own_stream_retry.c freetvboxd/pip_rules.c \
    freetvboxd/surround_sound.c freetvboxd/playback_tempo.c freetvboxd/playback_tempo_rules.c \
    freetvboxd/tests/maker_pretend.c freetvboxd/maker_places.c freetvboxd/maker_code.c \
    freetvboxd/timeshift_rules.c $player_parts -lpthread
  compile vendor_player_test -Ifreetvboxd -Iui freetvboxd/tests/vendor_player_test.c \
    freetvboxd/tests/player_stubs.c freetvboxd/timeshift_readers.c $player_parts -lpthread
  compile player_rescue_thread_test -Ifreetvboxd -Iui \
    freetvboxd/tests/player_rescue_thread_test.c freetvboxd/player_rescue.c \
    freetvboxd/cjson/cJSON.c -lpthread
  compile timeshift_readers_test -Ifreetvboxd freetvboxd/tests/timeshift_readers_test.c \
    freetvboxd/timeshift_readers.c -lpthread
  compile standby_entry_test -Ifreetvboxd freetvboxd/tests/standby_entry_test.c \
    freetvboxd/standby_entry.c
  compile player_wishes_test -Ifreetvboxd freetvboxd/tests/player_wishes_test.c \
    freetvboxd/player_wishes.c
  compile player_rescue_test -Ifreetvboxd freetvboxd/tests/player_rescue_test.c \
    freetvboxd/player_rescue.c freetvboxd/cjson/cJSON.c
  compile player_stopped_message_test -Ifreetvboxd -Iui \
    freetvboxd/tests/player_stopped_message_test.c freetvboxd/player_stopped_message.c \
    freetvboxd/clock_text.c freetvboxd/cjson/cJSON.c
  compile playback_tempo_rules_test -Ifreetvboxd freetvboxd/tests/playback_tempo_rules_test.c \
    freetvboxd/playback_tempo_rules.c
  compile backtrack_rules_test -Iui freetvboxd/tests/backtrack_rules_test.c \
    ui/ui_backtrack_rules.c
  compile address_rules_test -Iui freetvboxd/tests/address_rules_test.c ui/ui_address_rules.c
  compile fixed_address_test -Ifreetvboxd -Iui freetvboxd/tests/fixed_address_test.c \
    ui/ui_address_rules.c freetvboxd/durable_file.c freetvboxd/cjson/cJSON.c -lpthread
  compile network_rules_test -Iui freetvboxd/tests/network_rules_test.c ui/ui_network_rules.c
  compile up_next_rules_test -Iui freetvboxd/tests/up_next_rules_test.c ui/ui_up_next_rules.c
  compile media_rules_test -Iui freetvboxd/tests/media_rules_test.c ui/ui_media_rules.c \
    ui/ui_parental_rules.c ui/ui_ratings.c
  compile media_screen_test -Ifreetvboxd -Iui freetvboxd/tests/media_screen_test.c \
    freetvboxd/media_screen.c ui/ui_media_rules.c ui/ui_parental_rules.c ui/ui_ratings.c -lpthread
  compile radio_rules_test -Iui freetvboxd/tests/radio_rules_test.c ui/ui_radio_rules.c
  compile catch_up_rules_test -Iui freetvboxd/tests/catch_up_rules_test.c ui/ui_catch_up_rules.c
  compile watch_words_test -Ifreetvboxd freetvboxd/tests/watch_words_test.c \
    freetvboxd/watch_words.c freetvboxd/watch_words_guide.c freetvboxd/cjson/cJSON.c
  compile start_over_rules_test -Iui freetvboxd/tests/start_over_rules_test.c \
    ui/ui_start_over_rules.c
  compile playback_rules_test -Iui freetvboxd/tests/playback_rules_test.c \
    ui/ui_playback_rules.c
  compile pip_rules_test -Ifreetvboxd -Iui freetvboxd/tests/pip_rules_test.c \
    freetvboxd/pip_rules.c ui/ui_pip_rules.c
  compile subtitle_list_test -Ifreetvboxd freetvboxd/tests/subtitle_list_test.c \
    freetvboxd/subtitle_list.c
  compile usb_mounts_test -Ifreetvboxd freetvboxd/tests/usb_mounts_test.c freetvboxd/usb_mounts.c
  compile media_files_test -Ifreetvboxd freetvboxd/tests/media_files_test.c \
    freetvboxd/media_files.c freetvboxd/media_places.c freetvboxd/usb_mounts.c
  compile media_choice_test -Ifreetvboxd freetvboxd/tests/media_choice_test.c \
    freetvboxd/media_choice.c freetvboxd/ts_tracks.c
  compile media_subtitles_test -Ifreetvboxd -Iui freetvboxd/tests/media_subtitles_test.c \
    freetvboxd/media_subtitles.c freetvboxd/media_choice.c freetvboxd/ts_tracks.c
  compile media_api_test -Ifreetvboxd -Iui freetvboxd/tests/media_api_test.c \
    freetvboxd/media_api.c freetvboxd/media_session.c freetvboxd/media_facts.c \
    freetvboxd/media_choice.c freetvboxd/ts_tracks.c \
    freetvboxd/player_connection.c \
    freetvboxd/media_helper.c freetvboxd/media_files.c freetvboxd/media_places.c \
    freetvboxd/media_progress.c freetvboxd/media_home.c freetvboxd/media_picture.c \
    freetvboxd/picture.c freetvboxd/usb_mounts.c freetvboxd/games_runner.c \
    freetvboxd/sha256.c freetvboxd/child_limits.c freetvboxd/child_output.c \
    freetvboxd/monotonic.c freetvboxd/disk_flush.c freetvboxd/apart.c freetvboxd/watch_progress.c \
    freetvboxd/durable_save.c freetvboxd/durable_file.c freetvboxd/cjson/cJSON.c -lpthread
  compile media_helper_repair_test -Ifreetvboxd -Iui freetvboxd/tests/media_helper_repair_test.c \
    freetvboxd/media_helper.c freetvboxd/games_runner.c freetvboxd/sha256.c \
    freetvboxd/child_limits.c freetvboxd/child_output.c freetvboxd/disk_flush.c \
    freetvboxd/monotonic.c -lpthread
  compile game_files_test -Ifreetvboxd freetvboxd/tests/game_files_test.c freetvboxd/game_files.c \
    freetvboxd/game_times.c
  compile game_notice_test -Ifreetvboxd -Iui freetvboxd/tests/game_notice_test.c \
    freetvboxd/game_notice.c
  compile game_picture_notice_test -Ifreetvboxd -Iui freetvboxd/tests/game_picture_notice_test.c \
    freetvboxd/game_notice.c freetvboxd/game_picture.c freetvboxd/game_screen.c \
    freetvboxd/game_files.c
  compile game_screen_test -Ifreetvboxd -Iui freetvboxd/tests/game_screen_test.c \
    freetvboxd/game_screen.c freetvboxd/game_files.c
  compile recording_priority_test -Ifreetvboxd -Iui freetvboxd/tests/recording_priority_test.c \
    freetvboxd/recording_priority.c freetvboxd/recording_clash.c freetvboxd/clash_marks.c -lpthread
  compile late_recordings_test -Ifreetvboxd freetvboxd/tests/late_recordings_test.c \
    freetvboxd/late_recordings.c freetvboxd/cjson/cJSON.c -lm
  compile present_programmes_test -Ifreetvboxd freetvboxd/tests/present_programmes_test.c \
    freetvboxd/present_programmes.c -lpthread
  compile live_takeback_test -Ifreetvboxd -Iui freetvboxd/tests/live_takeback_test.c \
    freetvboxd/live_takeback.c freetvboxd/recording_clash.c -lpthread
  compile tv_follow_test -Ifreetvboxd -Iui freetvboxd/tests/tv_follow_test.c freetvboxd/tv_follow.c
  compile tv_power_report_test -Ifreetvboxd -Iui freetvboxd/tests/tv_power_report_test.c \
    freetvboxd/tv_power_report.c
  compile tv_ask_plan_test -Ifreetvboxd -Iui freetvboxd/tests/tv_ask_plan_test.c \
    freetvboxd/tv_ask_plan.c freetvboxd/tv_power_report.c freetvboxd/tv_follow.c
  compile still_there_experiment_test -Ifreetvboxd -Iui \
    freetvboxd/tests/still_there_experiment_test.c freetvboxd/still_there_experiment.c
  compile no_use_test -Ifreetvboxd freetvboxd/tests/no_use_test.c freetvboxd/no_use.c
  compile settings_sort_test -Ifreetvboxd -Iui freetvboxd/tests/settings_sort_test.c \
    $settings_sources -lpthread
  compile settings_film_test -Ifreetvboxd -Iui freetvboxd/tests/settings_film_test.c \
    $settings_sources -lpthread
  compile settings_game_test -Ifreetvboxd -Iui freetvboxd/tests/settings_game_test.c \
    $settings_sources -lpthread
  compile settings_space_test -Ifreetvboxd -Iui freetvboxd/tests/settings_space_test.c \
    $settings_sources -lpthread
  compile settings_corner_goals_test -Ifreetvboxd -Iui \
    freetvboxd/tests/settings_corner_goals_test.c $settings_sources -lpthread
  compile settings_surround_sound_test -Ifreetvboxd -Iui \
    freetvboxd/tests/settings_surround_sound_test.c $settings_sources -lpthread
  compile settings_picture_test -Ifreetvboxd -Iui \
    freetvboxd/tests/settings_picture_test.c $settings_sources -lpthread
  compile settings_radio_test -Ifreetvboxd -Iui \
    freetvboxd/tests/settings_radio_test.c $settings_sources -lpthread
  compile surround_sound_test -Ifreetvboxd -Iui freetvboxd/tests/surround_sound_test.c \
    freetvboxd/surround_sound.c
  compile settings_scroll_bar_inset_test -Ifreetvboxd -Iui \
    freetvboxd/tests/settings_scroll_bar_inset_test.c $settings_sources -lpthread
  compile title_text_test -Iui freetvboxd/tests/title_text_test.c ui/ui_title_text.c
  compile settings_menu_title_test -Ifreetvboxd -Iui \
    freetvboxd/tests/settings_menu_title_test.c $settings_sources freetvboxd/box_name.c -lpthread
  compile child_limits_test -Ifreetvboxd freetvboxd/tests/child_limits_test.c \
    freetvboxd/child_limits.c
  compile http_accept_test -Ifreetvboxd freetvboxd/tests/http_accept_test.c \
    freetvboxd/http_accept.c freetvboxd/monotonic.c -lpthread
  compile durable_file_test -Ifreetvboxd freetvboxd/tests/durable_file_test.c \
    freetvboxd/durable_file.c
  compile durable_save_test -Ifreetvboxd freetvboxd/tests/durable_save_test.c \
    freetvboxd/durable_save.c freetvboxd/durable_file.c freetvboxd/monotonic.c -lpthread
  compile process_health_test -Ifreetvboxd freetvboxd/tests/process_health_test.c \
    freetvboxd/process_health.c
  compile chip_watchdog_test -Ifreetvboxd freetvboxd/tests/chip_watchdog_test.c \
    freetvboxd/chip_watchdog_rules.c
  compile monotonic_test -Ifreetvboxd freetvboxd/tests/monotonic_test.c freetvboxd/monotonic.c
  compile saved_clock_test "-DSAVED_CLOCK_TEST_DIRECTORY=\"$out/saved_clock\"" \
    "-DCLOCK_SYNCED_MARKER=\"$out/saved_clock/synced\"" \
    "-DCLOCK_RESTORED_MARKER=\"$out/saved_clock/restored\"" -Ifreetvboxd \
    freetvboxd/tests/saved_clock_test.c freetvboxd/saved_clock.c
  compile timeshift_test "-DTIMESHIFT_BASE=\"$out/timeshift\"" -Ifreetvboxd -Iui \
    freetvboxd/tests/timeshift_test.c freetvboxd/timeshift.c freetvboxd/timeshift_rules.c -lpthread
  compile timeshift_length_test "-DTIMESHIFT_BASE=\"$out/timeshift-length\"" \
    -DTIMESHIFT_STATVFS=fake_statvfs -Ifreetvboxd -Iui freetvboxd/tests/timeshift_length_test.c \
    freetvboxd/timeshift_rules.c -lpthread
  compile games_runner_test -Ifreetvboxd freetvboxd/tests/games_runner_test.c \
    freetvboxd/games_runner.c freetvboxd/sha256.c \
    freetvboxd/disk_flush.c freetvboxd/monotonic.c -lpthread
  compile licence_files_test -Ifreetvboxd freetvboxd/tests/licence_files_test.c \
    freetvboxd/licence_files.c -lpthread
  compile boot_files_test -Ifreetvboxd freetvboxd/tests/boot_files_test.c freetvboxd/boot_files.c \
    freetvboxd/disk_flush.c freetvboxd/monotonic.c -lpthread
  compile uninstall_test -Ifreetvboxd freetvboxd/tests/uninstall_test.c freetvboxd/uninstall_rules.c
  compile kids_gate_test -Ifreetvboxd -Iui freetvboxd/tests/kids_gate_test.c \
    freetvboxd/kids_gate.c ui/ui_kids_rules.c ui/ui_parental_rules.c ui/ui_ratings.c
  compile release_abilities_test -Ifreetvboxd freetvboxd/tests/release_abilities_test.c \
    freetvboxd/release_abilities.c freetvboxd/durable_file.c
  compile kids_rules_test -Ifreetvboxd -Iui freetvboxd/tests/kids_rules_test.c \
    ui/ui_kids_rules.c ui/ui_parental_rules.c ui/ui_ratings.c
  compile kids_intro_motion_test -Iui freetvboxd/tests/kids_intro_motion_test.c \
    ui/ui_kids_intro_motion.c ui/ui_kids_intro_scene.c ui/ui_kids_intro_games.c \
    ui/ui_kids_intro_playground.c ui/ui_kids_intro_yard.c -lm
  compile kids_intro_sounds_test -Ifreetvboxd -Iui freetvboxd/tests/kids_intro_sounds_test.c \
    freetvboxd/sound_pack.c freetvboxd/sound_adpcm.c ui/ui_kids_intro_motion.c \
    ui/ui_kids_intro_scene.c ui/ui_kids_intro_games.c ui/ui_kids_intro_playground.c \
    ui/ui_kids_intro_yard.c -lm
  compile kids_intro_paint_test -Iui freetvboxd/tests/kids_intro_paint_test.c \
    ui/ui_kids_intro_paint.c -lm
  compile kids_intro_turn_test -Ifreetvboxd -Iui freetvboxd/tests/kids_intro_turn_test.c \
    freetvboxd/kids_intro_turn.c freetvboxd/kids_intro_speed.c freetvboxd/durable_save.c \
    freetvboxd/durable_file.c freetvboxd/monotonic.c ui/ui_kids_intro_motion.c ui/ui_kids_intro_scene.c ui/ui_kids_intro_games.c \
    ui/ui_kids_intro_playground.c ui/ui_kids_intro_yard.c \
    -lm -lpthread
  compile kids_menu_test -Ifreetvboxd -Iui freetvboxd/tests/kids_menu_test.c \
    freetvboxd/kids_menu.c freetvboxd/kids_menu_api.c freetvboxd/kids_pictures.c \
    freetvboxd/large_file.c \
    freetvboxd/durable_file.c freetvboxd/settings_lock.c freetvboxd/sha256.c \
    freetvboxd/cjson/cJSON.c ui/ui_kids_rules.c ui/ui_parental_rules.c \
    ui/ui_ratings.c -lpthread
  compile parental_test -Ifreetvboxd -Iui freetvboxd/tests/parental_test.c freetvboxd/parental.c \
    freetvboxd/durable_file.c ui/ui_parental_rules.c ui/ui_ratings.c -lpthread
  compile remote_buttons_test -Ifreetvboxd -Iui freetvboxd/tests/remote_buttons_test.c \
    freetvboxd/remote_buttons.c freetvboxd/durable_file.c -lpthread
  compile button_capture_test -Ifreetvboxd -Iui freetvboxd/tests/button_capture_test.c \
    freetvboxd/button_capture.c freetvboxd/remote_buttons.c freetvboxd/durable_file.c -lpthread
  compile settings_lock_test -Ifreetvboxd freetvboxd/tests/settings_lock_test.c \
    freetvboxd/settings_lock.c freetvboxd/sha256.c -lpthread
  compile live_watch_test -Ifreetvboxd freetvboxd/tests/live_watch_test.c \
    freetvboxd/live_watch_rules.c freetvboxd/cjson/cJSON.c -lm
  compile live_watch_stop_test -Ifreetvboxd -Iui freetvboxd/tests/live_watch_stop_test.c \
    freetvboxd/live_watch_rules.c freetvboxd/cjson/cJSON.c -lpthread -lm
  compile parental_api_test -Ifreetvboxd -Iui freetvboxd/tests/parental_api_test.c \
    freetvboxd/parental_api.c freetvboxd/settings_lock.c freetvboxd/sha256.c \
    ui/ui_parental_rules.c freetvboxd/cjson/cJSON.c -lpthread
  compile recording_rules_test -Ifreetvboxd -Iui freetvboxd/tests/recording_rules_test.c \
    freetvboxd/recording_rules.c freetvboxd/keep_newest.c
  compile recorded_episodes_test -Ifreetvboxd freetvboxd/tests/recorded_episodes_test.c \
    freetvboxd/recorded_episodes.c freetvboxd/durable_file.c freetvboxd/cjson/cJSON.c
  compile record_by_time_test -Ifreetvboxd freetvboxd/tests/record_by_time_test.c \
    freetvboxd/record_by_time.c freetvboxd/cjson/cJSON.c
  compile record_by_time_api_test -Ifreetvboxd -Iui freetvboxd/tests/record_by_time_api_test.c \
    freetvboxd/record_by_time.c freetvboxd/cjson/cJSON.c -lpthread -lm
  compile cancel_recording_test -Ifreetvboxd freetvboxd/tests/cancel_recording_test.c \
    freetvboxd/cancel_recording.c freetvboxd/recording_rules.c freetvboxd/watch_words.c \
    freetvboxd/cjson/cJSON.c
  compile pending_follow_test -Ifreetvboxd -Iui freetvboxd/tests/pending_follow_test.c \
    freetvboxd/pending_follow.c
  compile guide_event_test -Ifreetvboxd freetvboxd/tests/guide_event_test.c \
    freetvboxd/guide_event.c freetvboxd/cjson/cJSON.c
  compile one_off_test -Ifreetvboxd freetvboxd/tests/one_off_test.c freetvboxd/cjson/cJSON.c
  compile guide_cancel_test -Ifreetvboxd -Iui freetvboxd/tests/guide_cancel_test.c \
    freetvboxd/cancel_recording.c freetvboxd/guide_event.c freetvboxd/live_record.c freetvboxd/recording_rules.c \
    freetvboxd/watch_words.c freetvboxd/watch_words_guide.c freetvboxd/cjson/cJSON.c -lpthread -lm
  compile schedule_cancel_test -Ifreetvboxd -Iui freetvboxd/tests/schedule_cancel_test.c \
    freetvboxd/cancel_recording.c freetvboxd/recording_rules.c freetvboxd/watch_words.c \
    freetvboxd/clash_marks.c freetvboxd/failed_recordings.c freetvboxd/durable_file.c \
    freetvboxd/record_by_time.c freetvboxd/recorded_episodes.c freetvboxd/recording_clash.c \
    freetvboxd/recording_priority.c freetvboxd/recorded_length.c freetvboxd/large_file.c \
    freetvboxd/late_recordings.c freetvboxd/present_programmes.c freetvboxd/monotonic.c \
    freetvboxd/cjson/cJSON.c -lpthread -lm
  compile late_programme_test -Ifreetvboxd -Iui freetvboxd/tests/late_programme_test.c \
    freetvboxd/cancel_recording.c freetvboxd/recording_rules.c freetvboxd/watch_words.c \
    freetvboxd/clash_marks.c freetvboxd/failed_recordings.c freetvboxd/durable_file.c \
    freetvboxd/record_by_time.c freetvboxd/recorded_episodes.c freetvboxd/recording_clash.c \
    freetvboxd/recording_priority.c freetvboxd/recorded_length.c freetvboxd/large_file.c \
    freetvboxd/late_recordings.c freetvboxd/present_programmes.c \
    freetvboxd/cjson/cJSON.c -lpthread -lm
  compile live_record_test -Ifreetvboxd -Iui freetvboxd/tests/live_record_test.c \
    freetvboxd/live_record.c freetvboxd/recording_rules.c freetvboxd/cjson/cJSON.c
  compile text_field_test -Ifreetvboxd -Iui freetvboxd/tests/text_field_test.c \
    freetvboxd/text_field.c freetvboxd/cjson/cJSON.c -lpthread
  compile title_search_test -Ifreetvboxd -Iui freetvboxd/tests/title_search_test.c \
    freetvboxd/title_search.c
  compile search_everywhere_test -Ifreetvboxd -Iui freetvboxd/tests/search_everywhere_test.c \
    freetvboxd/search_everywhere.c freetvboxd/spoken_guess.c freetvboxd/title_search.c \
    freetvboxd/voice_intent.c
  compile spoken_guess_test -Ifreetvboxd -Iui freetvboxd/tests/spoken_guess_test.c \
    freetvboxd/search_everywhere.c freetvboxd/spoken_guess.c freetvboxd/title_search.c \
    freetvboxd/voice_intent.c
  compile recording_light_test -Ifreetvboxd freetvboxd/tests/recording_light_test.c \
    freetvboxd/recording_light_rules.c
  compile sound_mix_test -Ifreetvboxd freetvboxd/tests/sound_mix_test.c freetvboxd/sound_mix.c \
    freetvboxd/sound_ring.c freetvboxd/sound_music.c freetvboxd/sound_engine.c \
    freetvboxd/sound_adpcm.c -lm
  compile sound_output_test -Ifreetvboxd -Iui freetvboxd/tests/sound_output_test.c \
    freetvboxd/sound_output.c freetvboxd/sound_queue.c freetvboxd/sound_mix.c \
    freetvboxd/sound_ring.c freetvboxd/sound_music.c freetvboxd/sound_engine.c \
    freetvboxd/sound_adpcm.c freetvboxd/sound_pack.c freetvboxd/sound_cues.c \
    freetvboxd/monotonic.c -lpthread -lm
  compile game_sounds_test -Ifreetvboxd freetvboxd/tests/game_sounds_test.c \
    freetvboxd/game_sounds.c freetvboxd/sound_pack.c freetvboxd/sound_cues.c \
    freetvboxd/sound_adpcm.c -lpthread
  compile game_music_test -Ifreetvboxd freetvboxd/tests/game_music_test.c freetvboxd/sound_music.c \
    freetvboxd/sound_mix.c freetvboxd/sound_ring.c freetvboxd/sound_engine.c \
    freetvboxd/sound_adpcm.c $out/game_music.c \
    $out/game_music_checks.c -lm
  compile wifi_boot_test -Ifreetvboxd freetvboxd/tests/wifi_boot_test.c \
    freetvboxd/wifi_boot.c freetvboxd/disk_flush.c freetvboxd/monotonic.c -lpthread
  compile disk_flush_test -Ifreetvboxd freetvboxd/tests/disk_flush_test.c freetvboxd/monotonic.c \
    -lpthread
  compile split_recordings_test -Ifreetvboxd -Iui freetvboxd/tests/split_recordings_test.c \
    freetvboxd/recorded_length.c freetvboxd/large_file.c freetvboxd/open_files.c \
    freetvboxd/ad_breaks.c freetvboxd/durable_file.c freetvboxd/disk_flush.c freetvboxd/monotonic.c \
    freetvboxd/cjson/cJSON.c -lpthread -lm
  compile recorded_length_test -Ifreetvboxd freetvboxd/tests/recorded_length_test.c \
    freetvboxd/recorded_length.c freetvboxd/large_file.c -lpthread
  compile box_requests_test -Ifreetvboxd freetvboxd/tests/box_requests_test.c \
    freetvboxd/box_requests.c -lpthread
  compile infrared_hold_test -Ifreetvboxd -Iui freetvboxd/tests/infrared_hold_test.c \
    freetvboxd/infrared_hold.c freetvboxd/bt_keymap.c
  compile power_plan_test -Ifreetvboxd freetvboxd/tests/power_plan_test.c freetvboxd/power_plan.c
  compile box_control_test -Ifreetvboxd -Iui freetvboxd/tests/box_control_test.c \
    freetvboxd/box_control.c freetvboxd/cjson/cJSON.c
  compile settings_api_test -Ifreetvboxd -Iui freetvboxd/tests/settings_api_test.c \
    freetvboxd/settings_api.c freetvboxd/remote_buttons.c freetvboxd/durable_file.c \
    freetvboxd/recording_rules.c freetvboxd/timeshift_rules.c ui/ui_playback_rules.c \
    ui/ui_title_text.c freetvboxd/cjson/cJSON.c
  compile private_page_test -Ifreetvboxd freetvboxd/tests/private_page_test.c \
    freetvboxd/private_page.c
  compile settings_unlocks_test -Iweb-app web-app/tests/settings_unlocks_test.c \
    web-app/settings_unlocks.c -lpthread
  compile pairing_test -DPAIRING_PIN_SECONDS=2 -DPAIRING_ATTEMPT_WINDOW_SECONDS=2 \
    -Iweb-app web-app/tests/pairing_test.c web-app/pairing.c freetvboxd/pin_gate.c -lpthread
  compile tvh_digest_test -Ifreetvboxd freetvboxd/tests/tvh_digest_test.c freetvboxd/tvh_digest.c
  compile tvh_streams_test -Ifreetvboxd freetvboxd/tests/tvh_streams_test.c \
    freetvboxd/tvh_streams.c freetvboxd/ts_tracks.c freetvboxd/cjson/cJSON.c
  compile tvheadend_logins_test -Ifreetvboxd freetvboxd/tests/tvheadend_logins_test.c \
    freetvboxd/tvheadend_logins_rules.c freetvboxd/cjson/cJSON.c
  compile apps_tuners_test -Ifreetvboxd freetvboxd/tests/apps_tuners_test.c \
    freetvboxd/apps_tuners.c freetvboxd/cjson/cJSON.c -lpthread
  compile tuner_sharing_test -Ifreetvboxd freetvboxd/tests/tuner_sharing_test.c \
    freetvboxd/tuner_sharing.c freetvboxd/cjson/cJSON.c
  compile computer_pairing_test -DCOMPUTER_PAIRING_SECONDS=2 -DCOMPUTER_PAIRING_WINDOW_SECONDS=60 \
    -DCOMPUTER_PAIRING_CONFIRM_SECONDS=1 -DCOMPUTER_PAIRING_DECAY_SECONDS=4 \
    '-DCOMPUTER_PAIRING_LOCKOUTS={1,2,3,4}' -Ifreetvboxd \
    freetvboxd/tests/computer_pairing_test.c freetvboxd/computer_pairing.c freetvboxd/pin_gate.c \
    -lpthread
  compile paired_computers_test -Ifreetvboxd freetvboxd/tests/paired_computers_test.c \
    freetvboxd/developer_access.c freetvboxd/cjson/cJSON.c -lpthread
  compile reset_settings_test -Ifreetvboxd -Iweb-app \
    freetvboxd/tests/reset_settings_test.c freetvboxd/tvheadend_logins_rules.c \
    freetvboxd/developer_access.c freetvboxd/cjson/cJSON.c web-app/pairing.c \
    freetvboxd/pin_gate.c freetvboxd/disk_flush.c freetvboxd/monotonic.c \
    -lpthread
  compile reset_now_test -Ifreetvboxd -Iui freetvboxd/tests/reset_now_test.c -lpthread
  compile tailnet_test -Ifreetvboxd freetvboxd/tests/tailnet_test.c freetvboxd/tailnet_view.c \
    freetvboxd/cjson/cJSON.c
  compile tailnet_swap_test -DKIT_DIRECTORY='"kit"' -DPOLL_SECONDS=1 \
    -DFOLDER='"state"' -Ifreetvboxd -Iui freetvboxd/tests/tailnet_swap_test.c \
    freetvboxd/tailnet.c freetvboxd/tailnet_view.c freetvboxd/cjson/cJSON.c -lpthread
  compile game_art_pack_files_test -Ifreetvboxd -Ibuild/generated \
    freetvboxd/tests/game_art_pack_files_test.c freetvboxd/game_art_pack_files.c \
    freetvboxd/sha256.c build/generated/game_art_pack_table.c
  compile game_art_kit_test -Ifreetvboxd -Ibuild/generated -I$out \
    freetvboxd/tests/game_art_kit_test.c freetvboxd/game_art_kit.c freetvboxd/kit_manifest.c \
    freetvboxd/update_manifest.c freetvboxd/sha256.c freetvboxd/ed25519.c \
    freetvboxd/cjson/cJSON.c freetvboxd/game_art_pack_files.c \
    build/generated/game_art_pack_table.c
}

compile() {
  local name=$1
  shift
  tests="$tests $name"
  rm -f $out/$name.failed
  { cc $cflags -std=gnu11 -Wall -Wextra -Werror -O2 -o $out/$name "$@" > $out/$name.build.log 2>&1 \
    || : > $out/$name.failed; } &
}

wait_for_builds() {
  local name failures=0
  wait
  for name in $tests; do
    [ -f $out/$name.failed ] || continue
    cat $out/$name.build.log
    echo "$name: build failed"
    failures=$((failures + 1))
  done
  [ $failures = 0 ] || exit 1
}

run_tests() {
  local name
  for name in $tests; do
    $out/$name
  done
  command -v node > /dev/null && node freetvboxd/tests/settings_doc_test.mjs
  command -v node > /dev/null && node freetvboxd/tests/reset_files_test.mjs
  command -v node > /dev/null && node freetvboxd/tests/agent_screens_test.mjs
}

run_32_bit_clock_tests() {
  if ! command -v docker > /dev/null || ! docker image inspect freetvbox-re > /dev/null 2>&1; then
    echo "32-bit clock tests: skipped, need docker and the freetvbox-re image"
    return
  fi
  docker run --rm --cap-add SYS_ADMIN --security-opt apparmor=unconfined -v "$PWD":/v \
    freetvbox-re sh /v/freetvboxd/tests/clock_wrap_arm.sh
  docker run --rm -v "$PWD":/v freetvbox-re sh /v/freetvboxd/tests/maker_library_arm.sh
}

run_watchdog_test() {
  if command -v docker > /dev/null; then
    sh tools/box-shell/run.sh
    sh tools/box-network/run.sh
    docker run --rm -v "$PWD":/v alpine:3 sh /v/freetvboxd/tests/watchdog_test.sh
    docker run --rm -v "$PWD":/v alpine:3 sh /v/freetvboxd/tests/update_runner_test.sh
    docker run --rm -v "$PWD":/v alpine:3 sh /v/freetvboxd/tests/update_script_restore_test.sh
    docker run --rm -v "$PWD":/v alpine:3 sh /v/freetvboxd/tests/wifi_network_test.sh
    docker run --rm -v "$PWD":/v alpine:3 sh /v/freetvboxd/tests/dlna_name_test.sh
    docker run --rm -v "$PWD":/v alpine:3 sh /v/freetvboxd/tests/dlna_shared_test.sh
    docker run --rm -v "$PWD":/v alpine:3 sh /v/freetvboxd/tests/dlna_missed_test.sh
    docker run --rm -v "$PWD":/v alpine:3 sh /v/freetvboxd/tests/hostname_test.sh
    docker run --rm -v "$PWD":/v alpine:3 sh /v/freetvboxd/tests/tvheadend_loopback_test.sh
    docker run --rm -v "$PWD":/v alpine:3 sh /v/freetvboxd/tests/recorder_program_test.sh
    docker run --rm -v "$PWD":/v alpine:3 sh /v/freetvboxd/tests/disk_retry_test.sh
  else
    echo "watchdog_test, update_runner_test, update_script_restore_test, wifi_network_test," \
      "dlna_name_test, dlna_shared_test, dlna_missed_test, hostname_test," \
      "tvheadend_loopback_test, recorder_program_test, disk_retry_test:" \
      "skipped, need docker for BusyBox sh"
  fi
}

main "$@"
