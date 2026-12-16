// com_m_audio_FWOzonicDevice::initHardware
// Entry: 00016a5c
// Source: Ghidra 12.1.4 headless DecompList.java, 2026-12-14 (oz0)

/* com_m_audio_FWOzonicDevice::initHardware(IOService*) */

char __thiscall
com_m_audio_FWOzonicDevice::initHardware(com_m_audio_FWOzonicDevice *this,IOService *param_1)

{
  char cVar1;
  
  cVar1 = (*(code *)PTR_initHardware_0003b300)(this);
  if (cVar1 != '\0') {
    m_audio_FWb::BaseChannelGroup::SendLevelsToDevice((int *)(this + 0xdf8));
  }
  return cVar1;
}
