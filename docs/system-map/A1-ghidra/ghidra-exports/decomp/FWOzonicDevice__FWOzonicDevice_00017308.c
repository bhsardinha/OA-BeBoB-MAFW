// com_m_audio_FWOzonicDevice::com_m_audio_FWOzonicDevice
// Entry: 00017308
// Source: Ghidra 12.1.4 headless DecompList.java, 2026-12-14 (oz0)

/* com_m_audio_FWOzonicDevice::com_m_audio_FWOzonicDevice(OSMetaClass const*) */

void __thiscall
com_m_audio_FWOzonicDevice::com_m_audio_FWOzonicDevice
          (com_m_audio_FWOzonicDevice *this,OSMetaClass *param_1)

{
  FWRev2AudioDevice::FWRev2AudioDevice((FWRev2AudioDevice *)this,param_1);
  *(undefined ***)this = &PTR__com_m_audio_FWOzonicDevice_0003e0b0;
  FWSettingsLevels::FWSettingsLevels((FWSettingsLevels *)(this + 0x2d0));
  m_audio_FWb::ConcreteChannelGroup<4u>::ConcreteChannelGroup
            ((ConcreteChannelGroup<4u> *)(this + 0xd30));
  m_audio_FWb::ConcreteChannelGroup<4u>::ConcreteChannelGroup
            ((ConcreteChannelGroup<4u> *)(this + 0xdf8));
  return;
}
