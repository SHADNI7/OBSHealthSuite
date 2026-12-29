# OBS Stability Doctor report schema v1

Stable JSON envelope, UTF-8. Consumers must allow future extra fields and
preserve null for unknown data. No secrets, stream URLs, access tokens,
absolute source paths or device IDs should be in metadata.

    schema_version: 1
    plugin: "OBS Stability Doctor"
    plugin_version: string
    started_utc: ISO-8601 UTC
    ended_utc: ISO-8601 UTC or null (partial/running report)
    session_type: "live_monitoring"|"formal_test"
    session_status: "active"|"finished"
    live_monitoring: boolean (actual observation, not UI preference)
    summary_scope: "since_live_activation"|"entire_formal_test"
    raw_samples_scope: "rolling_last_120_observations"|"bounded_formal_test_tail"
    findings_scope: "recent_25_seconds"|"entire_formal_test"
    duration_ms: number
    stop_reason: string
    settings: {minutes: 0|5|10|15|30, mode: "obs"|"record"|"stream"|"stress", compact: bool, live: bool, theme: string, fontFamily: string, fontPointSize: 10–20, enabledMetrics: integer 0..255, metricMaskVersion: 2, sample_interval_ms: 1000}
    coverage: {selected_groups: 0..8, total_groups: 8, latest_measured_groups: 0..8, selection_fixed_for_observation: true}
    metadata: object (whitelisted contextual information, may contain nulls)
    rating: human-readable Russian string
    methods: object (sampling/method definitions)
    summary: {metric: {valid_count,missing_count,min,avg,max,sum}}
    session_totals: {render_total,render_lost,render_loss_pct,encode_total,encode_lost,
                     encode_loss_pct,network_total,network_lost,network_loss_pct}
    findings: [{id,severity,category,observed,likely_cause,check,recommendation,risk,occurrences}]
    raw_samples: [{elapsed_ms,values:{metric:number|null},unavailable:{metric:reason},events:[string]}]
    raw_sample_limit: 120 (live) or 10800 (formal)
    total_observations: number
    omitted_oldest_raw_samples: number
    last_unavailable_reasons: {metric:string}
    risk_notice: string

Severity enum INFO/WARNING/CRITICAL. Count is number of observations or
observed events that triggered a rule; severity is the maximum observed during formal tests. Live findings contain latest severity and recent count over 25 seconds, with last_seen_elapsed_ms. Live raw samples are bounded to the last 120 observations; aggregate metrics cover the entire activation interval.
Cause and recommendation are hypotheses, not confirmed attribution.

Each observation represents ~1 s but actual elapsed_ms may vary. Frame_ms
values are real OBS callback cadence intervals collected between samples.
fps_1low and fps_01low are **rolling bounded frame sample estimates**, not
game FPS, not derived from one-second FPS observations, not the global
session percentile; summary min/avg/max summarize those rolling estimates.
summary.sum only has operational meaning for counter deltas, not FPS/
temperature/percentages. Session totals form measured numerator/denominator
ratios across valid intervals. Missing measurements are never treated as 0.

Key groups:
- fps, frame_ms_avg, frame_ms_max, fps_1low, fps_01low,
  render_frame_ms_avg, target_frame_ms, tick_samples, tick_samples_dropped.
- render_total_delta, render_lag_delta, render_lag_pct,
  encode_total_delta, encode_lag_delta, encode_lag_pct.
- network_total_delta, network_drop_delta, network_drop_pct,
  bitrate_kbps, target_kbps, congestion_pct, reconnecting,
  record_bitrate_kbps.
- obs_cpu_pct, system_cpu_pct, gpu_3d_pct, gpu_encode_pct.
- audio_sample_rate_hz, audio_max_buffer_ms, audio_fixed_buffering
  are configuration measurements; audio_buffer_ms, audio_dropped,
  audio_sync_ms, temperature_c, throttling, display_frame_ms
  are null without reliable actual sensors.
- optional sample_interval_ms.

If a counter decreases or output changes, first delta is unavailable. GPU
is max reported process engine load from Windows PDH. Reconnect is observed
state 0/1 when supported. No IP packet loss or RTT is inferred.

Profiles: section OBSStabilityDoctor, key json stores obs_data object with
minutes, mode and arrays of hotkeys start/stop/export. No OBS video, audio,
stream, recording, scene or OS settings are altered.

Metric group mask: 1 FPS/frame timing, 2 bitrate/stream state, 4 dropped render/encode/network frames, 8 CPU, 16 GPU, 32 audio, 64 disk, 128 RAM. Old six-bit masks migrate to eight bits preserving prior choices; old all-off remains zero; new groups default on otherwise. Settings mask version 2 specifies 0..255. Disabled metrics are null with explicit disabled reason; the selection is fixed for the observation. Shared hardware fields temperature/throttling are enabled if CPU or GPU selected.

New disk keys: disk_active_pct (100 - valid PDH idle percentage, PhysicalDisk _Total), disk_read_mbps / disk_write_mbps (decimal MB/s), disk_queue_depth (requests), disk_latency_ms (mean I/O ms, unavailable without transfers). RAM: ram_load_pct, ram_available_gib, ram_total_gib, ram_commit_total_gib, ram_commit_limit_gib, ram_commit_pct, ram_page_reads_per_sec. All system-wide; not per-process, not per-game, not exact OBS recording-drive metrics.

UI and human-readable text/HTML reports display decimal ГБ for capacities, converted from unchanged raw JSON *_gib values with multiplier 1.073741824. The raw sample and raw summary JSON schema/units are unchanged.

Schema includes system_gpu_pct (Windows PDH busiest physical engine across adapters/all processes, %; null for partial or unavailable data), separate from gpu_3d_pct and gpu_encode_pct (OBS PID). Live nominal sample_interval_ms 700, formal 1000, raw_samples_scope rolling_last_120_seconds, raw_window_ms 120000, live hard raw_sample_limit 180. Actual per-sample timestamps and sample_interval_ms retained. Profile preferences add controlsCollapsed, compactMetrics, favoriteMetrics (stable independent display masks, not acquisition).

Nominal sample_interval_ms 1000 in both modes; actual timestamps and 120s bounded history unchanged. Profile overviewMetrics and overviewCollapsed are presentation only. Legacy unavailable sensor field remains null for schema compatibility; no temperature acquisition or UI.

Schema uses group bit8 system network, mask version3 (0..511); v1 six-bit/v2 eight-bit migrate preserving old selections, new groups enabled unless all-off. Metrics system_net_down_mbps/up_mbps decimal megabits/sec instantaneous observed default-route physical adapter transfer delta (including LAN, not ISP capacity/speedtest); null on missing/ambiguous/virtual/first/reset/gap. No address/interface name exported, no throughput inference in advice. Existing fps_01low exposed individually; >=1000 valid OBS video tick intervals required.

System network supports fallback aggregate active confirmed physical Ethernet/Wi-Fi interfaces when default route is virtual/ambiguous/unavailable; no virtual/tunnel counted separately. Stable per-interface baselines; topology/reset/gap invalidates sample. Includes underlying encrypted VPN and LAN traffic. No ISP speed or traffic generation.

Microphone metrics include mic_peak_dbfs (input sample peak max dBFS), mic_clip_active (0/1, latched 4s), mic_clip_events (cumulative rising runs >= -0.1 dBFS), mic_last_clip_ms (actual session timestamp). Missing/no source yields null with reason. Same MetricAudio bit preserved. Favorited bits13/14 now microphone peak/events, new bit27 active. Local micSourceUuid omitted from reports. OBS volmeter input peak, no audio samples stored and no automatic source/gain changes.

Presentation includes independent presentation-only overviewOrder, compactOrder, favoriteOrder permutations of stable favoriteSpecs indices. Profile stores each as a compact JSON array string; reports use arrays. Missing/invalid orders use legacy group order (overview/compact) or ascending registry order (favorites). Duplicates, non-integer and out-of-range items are skipped; unlisted indices are appended in the corresponding legacy order. Selected masks and acquisition mask/version are unchanged. Reordering does not restart monitoring; hidden metrics retain slots.

Presentation includes expandedOrder, an independent presentation-only permutation of stable group indices 0–8 (acquisition bit 1 << index). Profile stores the full normalized list as a compact JSON array string; reports use arrays. Missing order defaults to the legacy ascending group order; duplicate, non-integer and invalid indices are skipped and unlisted groups appended ascending. Hidden groups retain their relative slots. The acquisition mask and all individual-metric display orders stay independent.

## Extended fields

Profile JSON adds `attentionEnabled`, `attentionFpsPercent`, `attentionDropPct`, `attentionCooldownSeconds`, `attentionIntervalSeconds`, `comparisonEnabled`, `incidentEnabled`, `alwaysOnTop`, `popoutAlwaysOnTop`, `popoutX/Y/W/H`, `advancedDiskEnabled`, `advancedCpuFrequencyEnabled`, `advancedVramEnabled`; legacy absence uses explicit defaults (advanced/compare/incident/pin default false). `overviewMetrics`/`compactMetrics` keep stable indices 0–27; new frame display keys append indices 28–39 (JSON integers exactly represent all masks). No automatic choice change. Retired favorites settings may remain as inert legacy fields, but runtime never creates a Favorites dock.

Frame keys `render_frames_observed/passed/missed`, `render_lag_observed_pct`, `encode_frames_observed/passed/skipped`, `encode_lag_observed_pct`, `network_frames_observed/passed/dropped`, `network_drop_observed_pct` are cumulative validated observation counters, not raw OBS lifetimes. Total can include known unpaired intervals; passed/lost/pct use only valid paired intervals. The current inactive/reset/missing interval returns null + reason; prior valid totals resume without adding unobserved gaps. JSON session totals retain paired total/lost/percent and add `*_paired_passed`, `*_observed_total`, `*_observed_intervals`. Cumulative snapshots are not summed again in report statistics.

Advanced dynamic keys `disk_0..31_read_mbps`, `disk_0..31_write_mbps` use decimal 1e6 bytes/s; `cpu_current_mhz` Windows complete logical processor CurrentMhz average; `gpu_0..7_vram_used_gib`, `_capacity_gib`, `_pct` dedicated-memory usage/capacity in raw binary GiB and percent by confirmed adapter slot. Generic numeric indexes only, no source path, drive serial or adapter LUID in exported samples. Disabled providers make no queries; unavailable providers/ambiguous mappings return null with reason or no confirmed adapter row. No shared-memory/process-budget approximation.

Opt-in comparison history is a separate bounded module-owned JSON of hashed profile identity + scope/mode/live + base and advanced acquisition masks + nominal interval, with only compact metric summaries and paired loss counts. No raw samples, names, credentials, paths or source/scene data. Incident history is bounded in RAM only (~5 minutes / max 320 samples, fixed allowlisted numeric metrics), frozen on actual abnormal active-stream event, not persisted per frame. Raw output errors are never copied to reports; only safe classification is shown. No additional sampling for the popout, warnings or inspector.

Presentation includes presentation-only overviewEnabled boolean; default false when absent (including previously saved profiles), explicit true restores the previous overview metrics/order/collapse state. It has no effect on acquisition, main compact/expanded graph visibility, analysis, alerts, incident history or popout collection.

Presentation includes presentation-only popoutMetrics/popoutOrder (independent graph mask and normalized ordering; absent legacy data inherits the prior overview selection), expandedDetailPins (bounded group mask) and expandedDetailGeometry (bounded per-group position/size). No additional acquisition. Window geometry validated against available screens upon reopening; unavailable screens fall back safely. Individual windows do not auto-open at startup.

Settings schema: The one-click selected popout snapshots currently visible primary metric keys in display order into existing popoutMetrics/popoutOrder, with independent window geometry and pin unchanged. Fixed compact card geometry is derived only from width, font, and metric schema; no sample, N/A, alert, or hover changes its height. Compact outlier text may be fitted, with full exact value in tooltip and untouched telemetry/history.

Session ratio is presentation-only; the current cumulative ratio is from the existing Session paired passed+lost values, not the independently observed total. The exact integer is bounded to 2^53-1. Missing/reset/unsupported current pairs remain N/A, no new collection. The primary percentages retain their original scope; interval percentages explicitly distinguish cumulative ratio row and exact tooltip.

Compact geometry is presentation-only; the current visible compact selected set shares maximum independent intrinsic header, ratio slot and fixed plot heights. Missing/non-applicable ratio slots are blank visual space, not metrics. No new settings or acquisition; geometry remeasured on selected-set, actual width and font changes only. Expanded detail unchanged.

Presentation includes a bounded popoutDensity presentation preference (0 smaller, 1 standard/default for older profiles, 2 larger). It has no effect on metric acquisition or report counters. Selection, width, font and density determine fixed shared card geometry; live samples never change height.
