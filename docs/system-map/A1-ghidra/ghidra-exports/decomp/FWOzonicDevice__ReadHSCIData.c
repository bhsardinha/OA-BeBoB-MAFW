// com_m_audio_FWOzonicDevice::ReadHSCIData
// Entry: 00016efa
// Source: Ghidra 12.1.4 headless DecompList.java, 2026-12-14 (oz0)

/* com_m_audio_FWOzonicDevice::ReadHSCIData(unsigned int*) */

void __thiscall
com_m_audio_FWOzonicDevice::ReadHSCIData(com_m_audio_FWOzonicDevice *this,uint *param_1)

{
  uint uVar1;
  
  uVar1 = (**(code **)(*(long *)this + 0xba0))(this);
  FWRev2AudioDevice::UpdatePeakMeters((FWRev2AudioDevice *)this,param_1,uVar1 >> 2);
  return;
}
