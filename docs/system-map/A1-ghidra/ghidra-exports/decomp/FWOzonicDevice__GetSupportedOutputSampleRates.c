// com_m_audio_FWOzonicDevice::GetSupportedOutputSampleRates
// Entry: 00016adc
// Source: Ghidra 12.1.4 headless DecompList.java, 2026-12-14 (oz0)

/* com_m_audio_FWOzonicDevice::GetSupportedOutputSampleRates() const */

undefined1 * com_m_audio_FWOzonicDevice::GetSupportedOutputSampleRates(void)

{
  return &kSupportedInputRatesArray;
}
