// com_m_audio_FWOzonicDevice::MapRoutingParameters
// Entry: 00016f28
// Source: Ghidra 12.1.4 headless DecompList.java, 2026-12-14 (oz0)

/* com_m_audio_FWOzonicDevice::MapRoutingParameters(m_audio_b_FWAVCAudioDevice::Routing&) */

undefined8 __thiscall
com_m_audio_FWOzonicDevice::MapRoutingParameters(com_m_audio_FWOzonicDevice *this,Routing *param_1)

{
  char cVar1;
  undefined8 uVar2;
  
  if ((*(int *)(param_1 + 4) - 1U < 2) && (*(int *)(param_1 + 8) - 1U < 2)) {
    cVar1 = m_audio_b_FWAVCAudioDevice::FetchRoutingEntry
                      ((m_audio_b_FWAVCAudioDevice *)this,param_1,8,(Routing *)&_kRouteTable_34909);
    if (cVar1 != '\0') {
      *(undefined4 *)(param_1 + 4) = 1;
      *(undefined4 *)(param_1 + 8) = 1;
    }
    uVar2 = 0;
  }
  else {
    uVar2 = 0xe00002c2;
  }
  return uVar2;
}
