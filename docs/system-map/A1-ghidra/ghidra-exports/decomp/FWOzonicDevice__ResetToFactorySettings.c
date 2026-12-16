// com_m_audio_FWOzonicDevice::ResetToFactorySettings
// Entry: 00016e3a
// Source: Ghidra 12.1.4 headless DecompList.java, 2026-12-14 (oz0)

/* com_m_audio_FWOzonicDevice::ResetToFactorySettings() */

void __thiscall com_m_audio_FWOzonicDevice::ResetToFactorySettings(com_m_audio_FWOzonicDevice *this)

{
  long lVar1;
  long lVar2;
  
  (*(code *)PTR_ResetToFactorySettings_0003b4b8)(this);
  (*(code *)PTR_ResetToFactorySettings_00048e68)(this + 0x2d0);
  lVar1 = (**(code **)(*(long *)(this + 0xd30) + 0x18))(this + 0xd30,0);
  lVar2 = (**(code **)(*(long *)(this + 0xd30) + 0x18))(this + 0xd30);
  *(undefined8 *)(lVar1 + 0x18) = 0;
  *(undefined8 *)(lVar2 + 0x18) = 0;
  m_audio_b_FWBaseArrayProp::Set((m_audio_b_FWBaseArrayProp *)(this + 0x2e0),0,0);
  m_audio_b_FWBaseArrayProp::Set((m_audio_b_FWBaseArrayProp *)(this + 0x2e0),1,0);
  m_audio_b_FWBaseArrayProp::Set((m_audio_b_FWBaseArrayProp *)(this + 0xc60),0,1);
  m_audio_b_FWBaseArrayProp::Set((m_audio_b_FWBaseArrayProp *)(this + 0xc60),1,1);
  return;
}
