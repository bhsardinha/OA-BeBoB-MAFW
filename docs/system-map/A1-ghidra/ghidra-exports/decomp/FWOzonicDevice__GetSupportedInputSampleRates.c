// com_m_audio_FWOzonicDevice::GetSupportedInputSampleRates
// Entry: 00016aea
// Source: Ghidra 12.1.4 headless DecompList.java, 2026-12-14 (oz0)

/* com_m_audio_FWOzonicDevice::GetSupportedInputSampleRates() const */

undefined1 * com_m_audio_FWOzonicDevice::GetSupportedInputSampleRates(void)

{
  return &kSupportedInputRatesArray;
}
