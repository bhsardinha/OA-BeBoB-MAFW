// com_m_audio_FWOzonicDevice::SetupAudioEngine
// Entry: 00016f7e
// Source: Ghidra 12.1.4 headless DecompList.java, 2026-12-14 (oz0)

/* com_m_audio_FWOzonicDevice::SetupAudioEngine(m_audio_b_FWBaseEngine*) */

void __thiscall
com_m_audio_FWOzonicDevice::SetupAudioEngine
          (com_m_audio_FWOzonicDevice *this,m_audio_b_FWBaseEngine *param_1)

{
  m_audio_b_FWBaseEngine::SetMIDIInputPorts
            (param_1,(m_audio_b_FWAudioDevice *)this,2,
             &SetupAudioEngine(m_audio_b_FWBaseEngine*)::kPortNames);
  m_audio_b_FWBaseEngine::SetMIDIOutputPorts
            (param_1,(m_audio_b_FWAudioDevice *)this,2,
             &SetupAudioEngine(m_audio_b_FWBaseEngine*)::kPortNames);
  *(undefined4 *)(param_1 + 0x2e4) = 4;
  *(undefined4 *)(param_1 + 0x2e0) = 4;
  *(undefined4 *)(param_1 + 0x2e8) = 1;
  *(undefined4 *)(param_1 + 0x2f0) = 4;
  *(undefined4 *)(param_1 + 0x2ec) = 4;
  *(undefined1 **)(param_1 + 800) = &kInputChannelMap;
  *(undefined1 **)(param_1 + 0x328) = &kInputChannelMap;
  return;
}
