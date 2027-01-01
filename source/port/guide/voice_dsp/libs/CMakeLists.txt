# Voice chat libraries, built from source: Opus 1.6.1 (with deep packet-loss concealment),
# WebRTC audio processing 2.1 and the Abseil it needs. Written by vendor_voice250.py.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(BUILD_SHARED_LIBS OFF)
set(BUILD_TESTING OFF)
set(ABSL_PROPAGATE_CXX_STD ON)
set(ABSL_ENABLE_INSTALL OFF)
set(OPUS_DEEP_PLC ON CACHE BOOL "Opus deep packet-loss concealment" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
add_subdirectory(opus EXCLUDE_FROM_ALL)
add_subdirectory(abseil-cpp EXCLUDE_FROM_ALL)

set(uno_apm_sources
  webrtc/webrtc/rtc_base/checks.cc
  webrtc/webrtc/rtc_base/containers/flat_tree.cc
  webrtc/webrtc/rtc_base/event.cc
  webrtc/webrtc/rtc_base/event_tracer.cc
  webrtc/webrtc/rtc_base/experiments/field_trial_parser.cc
  webrtc/webrtc/rtc_base/logging.cc
  webrtc/webrtc/rtc_base/memory/aligned_malloc.cc
  webrtc/webrtc/rtc_base/platform_thread.cc
  webrtc/webrtc/rtc_base/platform_thread_types.cc
  webrtc/webrtc/rtc_base/race_checker.cc
  webrtc/webrtc/rtc_base/random.cc
  webrtc/webrtc/rtc_base/string_encode.cc
  webrtc/webrtc/rtc_base/string_to_number.cc
  webrtc/webrtc/rtc_base/string_utils.cc
  webrtc/webrtc/rtc_base/strings/string_builder.cc
  webrtc/webrtc/rtc_base/synchronization/sequence_checker_internal.cc
  webrtc/webrtc/rtc_base/synchronization/yield_policy.cc
  webrtc/webrtc/rtc_base/system/file_wrapper.cc
  webrtc/webrtc/rtc_base/system_time.cc
  webrtc/webrtc/rtc_base/time_utils.cc
  webrtc/webrtc/rtc_base/zero_memory.cc
  webrtc/webrtc/api/audio/audio_frame.cc
  webrtc/webrtc/api/audio/audio_processing.cc
  webrtc/webrtc/api/audio/audio_processing_statistics.cc
  webrtc/webrtc/api/audio/channel_layout.cc
  webrtc/webrtc/api/audio/echo_canceller3_config.cc
  webrtc/webrtc/api/rtp_headers.cc
  webrtc/webrtc/api/rtp_packet_info.cc
  webrtc/webrtc/api/task_queue/task_queue_base.cc
  webrtc/webrtc/api/units/frequency.cc
  webrtc/webrtc/api/units/time_delta.cc
  webrtc/webrtc/api/units/timestamp.cc
  webrtc/webrtc/api/video/color_space.cc
  webrtc/webrtc/api/video/hdr_metadata.cc
  webrtc/webrtc/api/video/video_content_type.cc
  webrtc/webrtc/api/video/video_timing.cc
  webrtc/webrtc/system_wrappers/source/cpu_features.cc
  webrtc/webrtc/system_wrappers/source/denormal_disabler.cc
  webrtc/webrtc/system_wrappers/source/field_trial.cc
  webrtc/webrtc/system_wrappers/source/metrics.cc
  webrtc/webrtc/system_wrappers/source/sleep.cc
  webrtc/webrtc/common_audio/audio_converter.cc
  webrtc/webrtc/common_audio/audio_util.cc
  webrtc/webrtc/common_audio/channel_buffer.cc
  webrtc/webrtc/common_audio/fir_filter_c.cc
  webrtc/webrtc/common_audio/fir_filter_factory.cc
  webrtc/webrtc/common_audio/resampler/push_resampler.cc
  webrtc/webrtc/common_audio/resampler/push_sinc_resampler.cc
  webrtc/webrtc/common_audio/resampler/resampler.cc
  webrtc/webrtc/common_audio/resampler/sinc_resampler.cc
  webrtc/webrtc/common_audio/resampler/sinusoidal_linear_chirp_source.cc
  webrtc/webrtc/common_audio/ring_buffer.c
  webrtc/webrtc/common_audio/signal_processing/auto_correlation.c
  webrtc/webrtc/common_audio/signal_processing/auto_corr_to_refl_coef.c
  webrtc/webrtc/common_audio/signal_processing/complex_bit_reverse.c
  webrtc/webrtc/common_audio/signal_processing/complex_fft.c
  webrtc/webrtc/common_audio/signal_processing/copy_set_operations.c
  webrtc/webrtc/common_audio/signal_processing/cross_correlation.c
  webrtc/webrtc/common_audio/signal_processing/division_operations.c
  webrtc/webrtc/common_audio/signal_processing/dot_product_with_scale.cc
  webrtc/webrtc/common_audio/signal_processing/downsample_fast.c
  webrtc/webrtc/common_audio/signal_processing/filter_ar.c
  webrtc/webrtc/common_audio/signal_processing/filter_ar_fast_q12.c
  webrtc/webrtc/common_audio/signal_processing/energy.c
  webrtc/webrtc/common_audio/signal_processing/filter_ma_fast_q12.c
  webrtc/webrtc/common_audio/signal_processing/get_hanning_window.c
  webrtc/webrtc/common_audio/signal_processing/get_scaling_square.c
  webrtc/webrtc/common_audio/signal_processing/ilbc_specific_functions.c
  webrtc/webrtc/common_audio/signal_processing/levinson_durbin.c
  webrtc/webrtc/common_audio/signal_processing/lpc_to_refl_coef.c
  webrtc/webrtc/common_audio/signal_processing/min_max_operations.c
  webrtc/webrtc/common_audio/signal_processing/randomization_functions.c
  webrtc/webrtc/common_audio/signal_processing/real_fft.c
  webrtc/webrtc/common_audio/signal_processing/refl_coef_to_lpc.c
  webrtc/webrtc/common_audio/signal_processing/resample_48khz.c
  webrtc/webrtc/common_audio/signal_processing/resample_by_2.c
  webrtc/webrtc/common_audio/signal_processing/resample_by_2_internal.c
  webrtc/webrtc/common_audio/signal_processing/resample.c
  webrtc/webrtc/common_audio/signal_processing/resample_fractional.c
  webrtc/webrtc/common_audio/signal_processing/spl_init.c
  webrtc/webrtc/common_audio/signal_processing/spl_inl.c
  webrtc/webrtc/common_audio/signal_processing/splitting_filter.c
  webrtc/webrtc/common_audio/signal_processing/spl_sqrt.c
  webrtc/webrtc/common_audio/signal_processing/sqrt_of_one_minus_x_squared.c
  webrtc/webrtc/common_audio/signal_processing/vector_scaling_operations.c
  webrtc/webrtc/common_audio/smoothing_filter.cc
  webrtc/webrtc/common_audio/third_party/ooura/fft_size_128/ooura_fft.cc
  webrtc/webrtc/common_audio/third_party/ooura/fft_size_256/fft4g.cc
  webrtc/webrtc/common_audio/third_party/spl_sqrt_floor/spl_sqrt_floor.c
  webrtc/webrtc/common_audio/vad/vad.cc
  webrtc/webrtc/common_audio/vad/vad_core.c
  webrtc/webrtc/common_audio/vad/vad_filterbank.c
  webrtc/webrtc/common_audio/vad/vad_gmm.c
  webrtc/webrtc/common_audio/vad/vad_sp.c
  webrtc/webrtc/common_audio/vad/webrtc_vad.c
  webrtc/webrtc/modules/audio_processing/aec_dump/null_aec_dump_factory.cc
  webrtc/webrtc/modules/audio_processing/aec3/adaptive_fir_filter.cc
  webrtc/webrtc/modules/audio_processing/aec3/adaptive_fir_filter_erl.cc
  webrtc/webrtc/modules/audio_processing/aec3/aec3_common.cc
  webrtc/webrtc/modules/audio_processing/aec3/aec3_fft.cc
  webrtc/webrtc/modules/audio_processing/aec3/aec_state.cc
  webrtc/webrtc/modules/audio_processing/aec3/alignment_mixer.cc
  webrtc/webrtc/modules/audio_processing/aec3/api_call_jitter_metrics.cc
  webrtc/webrtc/modules/audio_processing/aec3/block_buffer.cc
  webrtc/webrtc/modules/audio_processing/aec3/block_delay_buffer.cc
  webrtc/webrtc/modules/audio_processing/aec3/block_framer.cc
  webrtc/webrtc/modules/audio_processing/aec3/block_processor.cc
  webrtc/webrtc/modules/audio_processing/aec3/block_processor_metrics.cc
  webrtc/webrtc/modules/audio_processing/aec3/clockdrift_detector.cc
  webrtc/webrtc/modules/audio_processing/aec3/coarse_filter_update_gain.cc
  webrtc/webrtc/modules/audio_processing/aec3/comfort_noise_generator.cc
  webrtc/webrtc/modules/audio_processing/aec3/config_selector.cc
  webrtc/webrtc/modules/audio_processing/aec3/decimator.cc
  webrtc/webrtc/modules/audio_processing/aec3/dominant_nearend_detector.cc
  webrtc/webrtc/modules/audio_processing/aec3/downsampled_render_buffer.cc
  webrtc/webrtc/modules/audio_processing/aec3/echo_audibility.cc
  webrtc/webrtc/modules/audio_processing/aec3/echo_canceller3.cc
  webrtc/webrtc/modules/audio_processing/aec3/echo_path_delay_estimator.cc
  webrtc/webrtc/modules/audio_processing/aec3/echo_path_variability.cc
  webrtc/webrtc/modules/audio_processing/aec3/echo_remover.cc
  webrtc/webrtc/modules/audio_processing/aec3/echo_remover_metrics.cc
  webrtc/webrtc/modules/audio_processing/aec3/erle_estimator.cc
  webrtc/webrtc/modules/audio_processing/aec3/erl_estimator.cc
  webrtc/webrtc/modules/audio_processing/aec3/fft_buffer.cc
  webrtc/webrtc/modules/audio_processing/aec3/filter_analyzer.cc
  webrtc/webrtc/modules/audio_processing/aec3/frame_blocker.cc
  webrtc/webrtc/modules/audio_processing/aec3/fullband_erle_estimator.cc
  webrtc/webrtc/modules/audio_processing/aec3/matched_filter.cc
  webrtc/webrtc/modules/audio_processing/aec3/matched_filter_lag_aggregator.cc
  webrtc/webrtc/modules/audio_processing/aec3/moving_average.cc
  webrtc/webrtc/modules/audio_processing/aec3/multi_channel_content_detector.cc
  webrtc/webrtc/modules/audio_processing/aec3/refined_filter_update_gain.cc
  webrtc/webrtc/modules/audio_processing/aec3/render_buffer.cc
  webrtc/webrtc/modules/audio_processing/aec3/render_delay_buffer.cc
  webrtc/webrtc/modules/audio_processing/aec3/render_delay_controller.cc
  webrtc/webrtc/modules/audio_processing/aec3/render_delay_controller_metrics.cc
  webrtc/webrtc/modules/audio_processing/aec3/render_signal_analyzer.cc
  webrtc/webrtc/modules/audio_processing/aec3/residual_echo_estimator.cc
  webrtc/webrtc/modules/audio_processing/aec3/reverb_decay_estimator.cc
  webrtc/webrtc/modules/audio_processing/aec3/reverb_frequency_response.cc
  webrtc/webrtc/modules/audio_processing/aec3/reverb_model.cc
  webrtc/webrtc/modules/audio_processing/aec3/reverb_model_estimator.cc
  webrtc/webrtc/modules/audio_processing/aec3/signal_dependent_erle_estimator.cc
  webrtc/webrtc/modules/audio_processing/aec3/spectrum_buffer.cc
  webrtc/webrtc/modules/audio_processing/aec3/stationarity_estimator.cc
  webrtc/webrtc/modules/audio_processing/aec3/subband_erle_estimator.cc
  webrtc/webrtc/modules/audio_processing/aec3/subband_nearend_detector.cc
  webrtc/webrtc/modules/audio_processing/aec3/subtractor.cc
  webrtc/webrtc/modules/audio_processing/aec3/subtractor_output_analyzer.cc
  webrtc/webrtc/modules/audio_processing/aec3/subtractor_output.cc
  webrtc/webrtc/modules/audio_processing/aec3/suppression_filter.cc
  webrtc/webrtc/modules/audio_processing/aec3/suppression_gain.cc
  webrtc/webrtc/modules/audio_processing/aec3/transparent_mode.cc
  webrtc/webrtc/modules/audio_processing/aecm/aecm_core.cc
  webrtc/webrtc/modules/audio_processing/aecm/echo_control_mobile.cc
  webrtc/webrtc/modules/audio_processing/agc/agc.cc
  webrtc/webrtc/modules/audio_processing/agc/agc_manager_direct.cc
  webrtc/webrtc/modules/audio_processing/agc/legacy/analog_agc.cc
  webrtc/webrtc/modules/audio_processing/agc/legacy/digital_agc.cc
  webrtc/webrtc/modules/audio_processing/agc/loudness_histogram.cc
  webrtc/webrtc/modules/audio_processing/agc/utility.cc
  webrtc/webrtc/modules/audio_processing/agc2/adaptive_digital_gain_controller.cc
  webrtc/webrtc/modules/audio_processing/agc2/agc2_testing_common.cc
  webrtc/webrtc/modules/audio_processing/agc2/biquad_filter.cc
  webrtc/webrtc/modules/audio_processing/agc2/clipping_predictor.cc
  webrtc/webrtc/modules/audio_processing/agc2/clipping_predictor_level_buffer.cc
  webrtc/webrtc/modules/audio_processing/agc2/compute_interpolated_gain_curve.cc
  webrtc/webrtc/modules/audio_processing/agc2/cpu_features.cc
  webrtc/webrtc/modules/audio_processing/agc2/fixed_digital_level_estimator.cc
  webrtc/webrtc/modules/audio_processing/agc2/gain_applier.cc
  webrtc/webrtc/modules/audio_processing/agc2/input_volume_controller.cc
  webrtc/webrtc/modules/audio_processing/agc2/input_volume_stats_reporter.cc
  webrtc/webrtc/modules/audio_processing/agc2/interpolated_gain_curve.cc
  webrtc/webrtc/modules/audio_processing/agc2/limiter.cc
  webrtc/webrtc/modules/audio_processing/agc2/limiter_db_gain_curve.cc
  webrtc/webrtc/modules/audio_processing/agc2/noise_level_estimator.cc
  webrtc/webrtc/modules/audio_processing/agc2/rnn_vad/auto_correlation.cc
  webrtc/webrtc/modules/audio_processing/agc2/rnn_vad/features_extraction.cc
  webrtc/webrtc/modules/audio_processing/agc2/rnn_vad/lp_residual.cc
  webrtc/webrtc/modules/audio_processing/agc2/rnn_vad/pitch_search.cc
  webrtc/webrtc/modules/audio_processing/agc2/rnn_vad/pitch_search_internal.cc
  webrtc/webrtc/modules/audio_processing/agc2/rnn_vad/rnn.cc
  webrtc/webrtc/modules/audio_processing/agc2/rnn_vad/rnn_fc.cc
  webrtc/webrtc/modules/audio_processing/agc2/rnn_vad/rnn_gru.cc
  webrtc/webrtc/modules/audio_processing/agc2/rnn_vad/spectral_features.cc
  webrtc/webrtc/modules/audio_processing/agc2/rnn_vad/spectral_features_internal.cc
  webrtc/webrtc/modules/audio_processing/agc2/saturation_protector.cc
  webrtc/webrtc/modules/audio_processing/agc2/saturation_protector_buffer.cc
  webrtc/webrtc/modules/audio_processing/agc2/speech_level_estimator.cc
  webrtc/webrtc/modules/audio_processing/agc2/speech_probability_buffer.cc
  webrtc/webrtc/modules/audio_processing/agc2/vad_wrapper.cc
  webrtc/webrtc/modules/audio_processing/agc2/vector_float_frame.cc
  webrtc/webrtc/modules/audio_processing/audio_buffer.cc
  webrtc/webrtc/modules/audio_processing/audio_processing_builder_impl.cc
  webrtc/webrtc/modules/audio_processing/audio_processing_impl.cc
  webrtc/webrtc/modules/audio_processing/capture_levels_adjuster/audio_samples_scaler.cc
  webrtc/webrtc/modules/audio_processing/capture_levels_adjuster/capture_levels_adjuster.cc
  webrtc/webrtc/modules/audio_processing/echo_control_mobile_impl.cc
  webrtc/webrtc/modules/audio_processing/echo_detector/circular_buffer.cc
  webrtc/webrtc/modules/audio_processing/echo_detector/mean_variance_estimator.cc
  webrtc/webrtc/modules/audio_processing/echo_detector/moving_max.cc
  webrtc/webrtc/modules/audio_processing/echo_detector/normalized_covariance_estimator.cc
  webrtc/webrtc/modules/audio_processing/gain_control_impl.cc
  webrtc/webrtc/modules/audio_processing/gain_controller2.cc
  webrtc/webrtc/modules/audio_processing/high_pass_filter.cc
  webrtc/webrtc/modules/audio_processing/include/aec_dump.cc
  webrtc/webrtc/modules/audio_processing/include/audio_frame_proxies.cc
  webrtc/webrtc/modules/audio_processing/logging/apm_data_dumper.cc
  webrtc/webrtc/modules/audio_processing/ns/fast_math.cc
  webrtc/webrtc/modules/audio_processing/ns/histograms.cc
  webrtc/webrtc/modules/audio_processing/ns/noise_estimator.cc
  webrtc/webrtc/modules/audio_processing/ns/noise_suppressor.cc
  webrtc/webrtc/modules/audio_processing/ns/ns_fft.cc
  webrtc/webrtc/modules/audio_processing/ns/prior_signal_model.cc
  webrtc/webrtc/modules/audio_processing/ns/prior_signal_model_estimator.cc
  webrtc/webrtc/modules/audio_processing/ns/quantile_noise_estimator.cc
  webrtc/webrtc/modules/audio_processing/ns/signal_model.cc
  webrtc/webrtc/modules/audio_processing/ns/signal_model_estimator.cc
  webrtc/webrtc/modules/audio_processing/ns/speech_probability_estimator.cc
  webrtc/webrtc/modules/audio_processing/ns/suppression_params.cc
  webrtc/webrtc/modules/audio_processing/ns/wiener_filter.cc
  webrtc/webrtc/modules/audio_processing/residual_echo_detector.cc
  webrtc/webrtc/modules/audio_processing/rms_level.cc
  webrtc/webrtc/modules/audio_processing/splitting_filter.cc
  webrtc/webrtc/modules/audio_processing/three_band_filter_bank.cc
  webrtc/webrtc/modules/audio_processing/utility/cascaded_biquad_filter.cc
  webrtc/webrtc/modules/audio_processing/utility/delay_estimator.cc
  webrtc/webrtc/modules/audio_processing/utility/delay_estimator_wrapper.cc
  webrtc/webrtc/modules/audio_processing/utility/pffft_wrapper.cc
  webrtc/webrtc/modules/audio_processing/vad/gmm.cc
  webrtc/webrtc/modules/audio_processing/vad/pitch_based_vad.cc
  webrtc/webrtc/modules/audio_processing/vad/pitch_internal.cc
  webrtc/webrtc/modules/audio_processing/vad/pole_zero_filter.cc
  webrtc/webrtc/modules/audio_processing/vad/standalone_vad.cc
  webrtc/webrtc/modules/audio_processing/vad/vad_audio_proc.cc
  webrtc/webrtc/modules/audio_processing/vad/vad_circular_buffer.cc
  webrtc/webrtc/modules/audio_processing/vad/voice_activity_detector.cc
  webrtc/webrtc/modules/audio_processing/aecm/aecm_core_c.cc
  webrtc/webrtc/modules/audio_coding/codecs/isac/main/source/filter_functions.c
  webrtc/webrtc/modules/audio_coding/codecs/isac/main/source/isac_vad.c
  webrtc/webrtc/modules/audio_coding/codecs/isac/main/source/pitch_estimator.c
  webrtc/webrtc/modules/audio_coding/codecs/isac/main/source/pitch_filter.c
  webrtc/webrtc/modules/third_party/fft/fft.c
  webrtc/webrtc/third_party/pffft/src/pffft.c
  webrtc/webrtc/third_party/rnnoise/src/rnn_vad_weights.cc)
set(uno_apm_x86
  webrtc/webrtc/common_audio/fir_filter_sse.cc
  webrtc/webrtc/common_audio/resampler/sinc_resampler_sse.cc
  webrtc/webrtc/common_audio/third_party/ooura/fft_size_128/ooura_fft_sse2.cc)
set(uno_apm_avx2
  webrtc/webrtc/common_audio/fir_filter_avx2.cc
  webrtc/webrtc/common_audio/resampler/sinc_resampler_avx2.cc
  webrtc/webrtc/modules/audio_processing/aec3/adaptive_fir_filter_avx2.cc
  webrtc/webrtc/modules/audio_processing/aec3/adaptive_fir_filter_erl_avx2.cc
  webrtc/webrtc/modules/audio_processing/aec3/fft_data_avx2.cc
  webrtc/webrtc/modules/audio_processing/aec3/matched_filter_avx2.cc
  webrtc/webrtc/modules/audio_processing/aec3/vector_math_avx2.cc
  webrtc/webrtc/modules/audio_processing/agc2/rnn_vad/vector_math_avx2.cc)
set(uno_apm_neon
  webrtc/webrtc/common_audio/fir_filter_neon.cc
  webrtc/webrtc/common_audio/resampler/sinc_resampler_neon.cc
  webrtc/webrtc/common_audio/signal_processing/cross_correlation_neon.c
  webrtc/webrtc/common_audio/signal_processing/downsample_fast_neon.c
  webrtc/webrtc/common_audio/signal_processing/min_max_operations_neon.c
  webrtc/webrtc/common_audio/third_party/ooura/fft_size_128/ooura_fft_neon.cc
  webrtc/webrtc/modules/audio_processing/aecm/aecm_core_neon.cc)

add_library(uno_apm STATIC ${uno_apm_sources})
target_include_directories(uno_apm PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/webrtc/webrtc)
target_compile_definitions(uno_apm PUBLIC WEBRTC_APM_DEBUG_DUMP=0 WEBRTC_LIBRARY_IMPL NDEBUG)
if(WIN32)
  target_compile_definitions(uno_apm PUBLIC WEBRTC_WIN NOMINMAX _USE_MATH_DEFINES _WINSOCKAPI_ __STDC_FORMAT_MACROS=1)
  target_link_libraries(uno_apm PUBLIC winmm)
else()
  target_compile_definitions(uno_apm PUBLIC WEBRTC_POSIX WEBRTC_LINUX _GNU_SOURCE)
  if(ANDROID)
    target_compile_definitions(uno_apm PUBLIC WEBRTC_ANDROID)
    target_sources(uno_apm PRIVATE webrtc/webrtc/rtc_base/system/warn_current_thread_is_deadlocked.cc)
    target_link_libraries(uno_apm PUBLIC log)
  endif()
endif()
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
  target_compile_definitions(uno_apm PUBLIC WEBRTC_ARCH_ARM64 WEBRTC_HAS_NEON)
  target_sources(uno_apm PRIVATE ${uno_apm_neon})
else()
  target_compile_definitions(uno_apm PUBLIC WEBRTC_ENABLE_AVX2)
  target_sources(uno_apm PRIVATE ${uno_apm_x86} ${uno_apm_avx2})
  set_source_files_properties(${uno_apm_x86} PROPERTIES COMPILE_OPTIONS "-msse2")
  set_source_files_properties(${uno_apm_avx2} PROPERTIES COMPILE_OPTIONS "-mavx2;-mfma")
endif()
target_compile_options(uno_apm PRIVATE -w)
target_link_libraries(uno_apm PUBLIC absl::base absl::flags absl::strings absl::synchronization absl::optional
  absl::inlined_vector absl::flat_hash_map absl::any_invocable)
