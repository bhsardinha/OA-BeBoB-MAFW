// com_m_audio_FWOzonicDevice::ResendCurrentMixerSettings
// Entry: 00016bdc
// Source: Ghidra 12.1.4 headless DecompList.java, 2026-12-14 (oz0)

/* WARNING: Switch with 1 destination removed at 0x00016c0f */
/* com_m_audio_FWOzonicDevice::ResendCurrentMixerSettings() */

undefined8 __thiscall
com_m_audio_FWOzonicDevice::ResendCurrentMixerSettings(com_m_audio_FWOzonicDevice *this)

{
  m_audio_b_FWBaseArrayProp *this_00;
  uint uVar1;
  undefined4 uVar2;
  ulong uVar3;
  uint uVar4;
  uint uVar5;
  
  (*(code *)PTR_ResendCurrentMixerSettings_0003b4b0)(this);
  if (this[0xbb2] != (com_m_audio_FWOzonicDevice)0x0) {
    (*(code *)PTR_SendLevelsToDevice_00047fe8)(this + 0xba0);
  }
  if (this[0xc12] != (com_m_audio_FWOzonicDevice)0x0) {
    (*(code *)PTR_SendLevelsToDevice_00047fe8)(this + 0xc00);
  }
  if (*(long **)(this + 0xb98) != (long *)0x0) {
    (**(code **)(**(long **)(this + 0xb98) + 0x28))();
  }
  if (*(long **)(this + 0xb90) != (long *)0x0) {
    uVar1 = (**(code **)(**(long **)(this + 0xb90) + 0x10))();
    this_00 = (m_audio_b_FWBaseArrayProp *)(this + 0x2e0);
    uVar4 = 0;
    uVar2 = m_audio_b_FWBaseArrayProp::Get(this_00,0);
    (**(code **)**(undefined8 **)(this + 0x318))(*(undefined8 **)(this + 0x318),1,uVar2);
    uVar2 = m_audio_b_FWBaseArrayProp::Get(this_00,1);
    (**(code **)**(undefined8 **)(this + 0x318))(*(undefined8 **)(this + 0x318),2,uVar2);
    uVar2 = m_audio_b_FWBaseArrayProp::Get(this_00,2);
    (**(code **)**(undefined8 **)(this + 0x318))(*(undefined8 **)(this + 0x318),3,uVar2);
    uVar2 = m_audio_b_FWBaseArrayProp::Get(this_00,3);
    (**(code **)**(undefined8 **)(this + 0x318))(*(undefined8 **)(this + 0x318),4,uVar2);
    if (uVar1 >> 1 != 0) {
      do {
        uVar2 = m_audio_b_FWBaseArrayProp::Get((m_audio_b_FWBaseArrayProp *)(this + 0xc60),uVar4);
        uVar5 = uVar4 + 2;
        uVar4 = uVar4 + 1;
        (**(code **)**(undefined8 **)(this + 0xc98))(*(undefined8 **)(this + 0xc98),uVar4,uVar2);
      } while (uVar5 <= uVar1 >> 1);
    }
  }
  if (*(long **)(this + 0xb80) != (long *)0x0) {
    uVar3 = (**(code **)(**(long **)(this + 0xb80) + 0x10))();
    if ((uVar3 >> 1 & 0x7fffffff) != 0) {
      uVar1 = 0;
      do {
        uVar2 = m_audio_b_FWBaseArrayProp::Get((m_audio_b_FWBaseArrayProp *)(this + 0xcc0),uVar1);
        uVar4 = uVar1 + 2;
        uVar1 = uVar1 + 1;
        (**(code **)**(undefined8 **)(this + 0xcf8))(*(undefined8 **)(this + 0xcf8),uVar1,uVar2);
      } while (uVar4 <= ((uint)(uVar3 >> 1) & 0x7fffffff));
    }
  }
  return 0;
}
