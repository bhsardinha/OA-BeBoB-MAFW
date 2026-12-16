// com_m_audio_FWOzonicDevice::GetRoundTripLatencyForFDF
// Entry: 00016af8
// Source: Ghidra 12.1.4 headless DecompList.java, 2026-12-14 (oz0)

/* com_m_audio_FWOzonicDevice::GetRoundTripLatencyForFDF(FDFValue) */

undefined8 __thiscall
com_m_audio_FWOzonicDevice::GetRoundTripLatencyForFDF(undefined8 param_1,int param_2)

{
  if (param_2 == 4) {
    return 0x172;
  }
  if (param_2 != 3) {
    if (param_2 == 2) {
      return 0xd0;
    }
    return 0xc2;
  }
  return 0x156;
}
