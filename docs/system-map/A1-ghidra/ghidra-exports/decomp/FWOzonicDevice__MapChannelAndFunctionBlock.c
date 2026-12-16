// com_m_audio_FWOzonicDevice::MapChannelAndFunctionBlock
// Entry: 00016b28
// Source: Ghidra 12.1.4 headless DecompList.java, 2026-12-14 (oz0)

/* com_m_audio_FWOzonicDevice::MapChannelAndFunctionBlock(m_audio_b_FWAVCAudioDevice::FunctionBlockMapping&)
    */

undefined8 __thiscall
com_m_audio_FWOzonicDevice::MapChannelAndFunctionBlock
          (com_m_audio_FWOzonicDevice *this,FunctionBlockMapping *param_1)

{
  undefined8 uVar1;
  FunctionBlockMapping FVar2;
  FunctionBlockMapping FVar3;
  
  FVar2 = param_1[4];
  FVar3 = param_1[5];
  switch(*(undefined4 *)param_1) {
  case 0:
  case 1:
  case 2:
  case 4:
  case 5:
  case 7:
  case 8:
  case 9:
    uVar1 = 0xe00002c2;
    goto LAB_00016bac;
  case 3:
    if (1 < (byte)((char)FVar3 - 1U)) {
      if (1 < (byte)((char)FVar3 - 3U)) {
LAB_00016b6c:
        uVar1 = 0xe00002c2;
        goto LAB_00016bac;
      }
      FVar2 = (FunctionBlockMapping)0x2;
LAB_00016b78:
      FVar3 = (FunctionBlockMapping)((char)FVar3 + -2);
      uVar1 = 0;
      goto LAB_00016bac;
    }
    FVar2 = (FunctionBlockMapping)0x1;
    break;
  case 6:
    if (1 < (byte)((char)FVar3 - 1U)) {
      if (1 < (byte)((char)FVar3 - 3U)) goto LAB_00016b6c;
      FVar2 = (FunctionBlockMapping)0x4;
      goto LAB_00016b78;
    }
    FVar2 = (FunctionBlockMapping)0x3;
  }
  uVar1 = 0;
LAB_00016bac:
  param_1[5] = FVar3;
  param_1[4] = FVar2;
  return uVar1;
}
