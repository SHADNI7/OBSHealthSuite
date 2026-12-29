#!/bin/sh
# Native syntax + standalone checks; no OBS or Windows DLL execution.
set -eu
S="${DOCTOR_TEST_SDK:-$(CDPATH= cd -- "$(dirname -- "$0")/../health-presets-test-sdk" && pwd)}"
P="${1:-.}"
Q="$S/qt-linux/usr/include/x86_64-linux-gnu/qt6"
O="$S/obs"
B="${DOCTOR_TEST_BUILD:-$P/build-linux-check}"
mkdir -p "$B"
set -- -std=c++20 -fPIC -I"$Q" -I"$Q/QtCore" -I"$Q/QtGui" -I"$Q/QtWidgets" -I"$S/qt-linux/usr/include" -I"$O/libobs" -I"$O/frontend/api" -I"$S" -I"$P/src"
if [ -f "$P/src/plugin.cpp" ]; then
  g++ "$@" -include immintrin.h -fsyntax-only "$P/src/plugin.cpp"
  printf '%s\n' 'PASS: full OBS module Linux syntax (not Windows ABI/link)'
fi
if [ -f "$P/tests/test_core.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_core.cpp" -l:libQt6Core.so.6 -o "$B/doctor-core-test"
  "$B/doctor-core-test"
fi
if [ -f "$P/tests/test_ui.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_ui.cpp" -l:libQt6Widgets.so.6 -l:libQt6Gui.so.6 -l:libQt6Core.so.6 -o "$B/doctor-ui-test"
  QT_QPA_PLATFORM=offscreen "$B/doctor-ui-test" -platform offscreen
fi
if [ -f "$P/tests/test_observation.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_observation.cpp" -o "$B/doctor-observation-test"
  "$B/doctor-observation-test"
fi
if [ -f "$P/tests/test_metrics_math.cpp" ]; then
  g++ "$@" -O2 -pthread "$P/tests/test_metrics_math.cpp" -o "$B/doctor-math-test"
  "$B/doctor-math-test"
fi
if [ -f "$P/tests/test_live.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_live.cpp" -l:libQt6Core.so.6 -o "$B/doctor-live-test"
  "$B/doctor-live-test"
fi
if [ -f "$P/tests/test_profile_fixture.cpp" ]; then
  g++ "$@" -O2 -include immintrin.h "$P/tests/test_profile_fixture.cpp" -l:libQt6Core.so.6 -o "$B/doctor-profile-fixture"
  "$B/doctor-profile-fixture"
fi
if [ -f "$P/tests/test_background.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_background.cpp" -l:libQt6Widgets.so.6 -l:libQt6Gui.so.6 -l:libQt6Core.so.6 -o "$B/doctor-background-test"
  QT_QPA_PLATFORM=offscreen "$B/doctor-background-test" -platform offscreen
fi
if [ -f "$P/tests/test_selection.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_selection.cpp" -l:libQt6Core.so.6 -o "$B/doctor-selection-test"
  "$B/doctor-selection-test"
fi
if [ -f "$P/tests/test_metric_selection.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_metric_selection.cpp" -l:libQt6Widgets.so.6 -l:libQt6Gui.so.6 -l:libQt6Core.so.6 -o "$B/doctor-metric-ui-test"
  QT_QPA_PLATFORM=offscreen "$B/doctor-metric-ui-test" -platform offscreen
fi
if [ -f "$P/tests/test_system_rules.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_system_rules.cpp" -l:libQt6Core.so.6 -o "$B/doctor-system-rules-test"
  "$B/doctor-system-rules-test"
fi
if [ -f "$P/tests/test_expanded_rows.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_expanded_rows.cpp" -l:libQt6Widgets.so.6 -l:libQt6Gui.so.6 -l:libQt6Core.so.6 -o "$B/doctor-expanded-rows-test"
  QT_QPA_PLATFORM=offscreen "$B/doctor-expanded-rows-test" -platform offscreen
fi
if [ -f "$P/tests/test_label_ink.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_label_ink.cpp" -l:libQt6Widgets.so.6 -l:libQt6Gui.so.6 -l:libQt6Core.so.6 -o "$B/doctor-label-ink-test"
  QT_QPA_PLATFORM=offscreen "$B/doctor-label-ink-test" -platform offscreen
fi

if [ -f "$P/tests/test_popup_contrast.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_popup_contrast.cpp" -l:libQt6Widgets.so.6 -l:libQt6Gui.so.6 -l:libQt6Core.so.6 -o "$B/doctor-popup-contrast-test"
  QT_QPA_PLATFORM=offscreen "$B/doctor-popup-contrast-test" -platform offscreen
fi

if [ -f "$P/tests/test_collapse.cpp" ]; then
  g++ "$@" -O2 "$P/tests/test_collapse.cpp" -l:libQt6Widgets.so.6 -l:libQt6Gui.so.6 -l:libQt6Core.so.6 -o "$B/doctor-collapse-test"
  QT_QPA_PLATFORM=offscreen "$B/doctor-collapse-test" -platform offscreen
fi

for test in test_compact_metrics test_compact_card_drag test_graph_curve test_graph_trace_ui test_control_bounds test_compact_card_height test_compact_live_stability test_compact_cohort test_frame_ratio_ui test_selected_popout_ui test_expanded_card_window test_expanded_detail_ui test_favorites_ui; do
  g++ "$@" -O2 "$P/tests/$test.cpp" -l:libQt6Widgets.so.6 -l:libQt6Gui.so.6 -l:libQt6Core.so.6 -o "$B/$test"
  QT_QPA_PLATFORM=offscreen "$B/$test" -platform offscreen
done

g++ "$@" -O2 "$P/tests/test_gpu_system.cpp" -o "$B/doctor-system-gpu-test"
"$B/doctor-system-gpu-test"

g++ "$@" -O2 "$P/tests/test_overview.cpp" -l:libQt6Widgets.so.6 -l:libQt6Gui.so.6 -l:libQt6Core.so.6 -o "$B/doctor-overview-test"
QT_QPA_PLATFORM=offscreen "$B/doctor-overview-test" -platform offscreen

# 1.4.1 added standalone Qt and mocked output ABI fixtures.
for test in test_frame_observation test_attention test_comparison test_incident test_advanced_hardware test_vram test_selected_popout_snapshot test_frame_ratio test_stream_incident_observer; do
  g++ "$@" -O2 "$P/tests/$test.cpp" -l:libQt6Core.so.6 -o "$B/$test"
  "$B/$test"
done
for test in test_retired_favorites test_incident_ui test_floating_pin test_popout_monitor test_popout_incident_fit test_overview_visibility test_compact_label_bounds test_observed_frame_ui test_attention_inspector test_advanced_hardware_ui; do
  g++ "$@" -O2 "$P/tests/$test.cpp" -l:libQt6Widgets.so.6 -l:libQt6Gui.so.6 -l:libQt6Core.so.6 -o "$B/$test"
  QT_QPA_PLATFORM=offscreen "$B/$test" -platform offscreen
done





