# Testing the OpenAudio driver with an M-Audio Ozonic

Thank you for helping. Nobody has run this driver with a real Ozonic yet: your run tells us whether it works and what to fix. It takes about 30 minutes and two restarts. Nothing is ever written to the keyboard's memory.

## What you need

- An **Intel** Mac with **macOS 15 Sequoia** (11 to 14 also work) and FireWire: a built-in FireWire port, or Apple's Thunderbolt to FireWire adapter.
- Your Ozonic and its FireWire cable.
- An administrator account on the Mac (you type its password twice).
- If an M-Audio or Avid FireWire driver is installed, remove it first.
- Three downloads from the release page (they land in your **Downloads** folder):
  - `ozonic-volunteer-kit.zip` (this kit),
  - `OA-BeBoB-MAFW-0.7.1-modern.dmg` (the driver and control panel),
  - `OpenAudio-Riddle-0.1.0.dmg` (the keyboard editor).

## Why SIP must be off

The driver is a kernel extension that is not signed by Apple. macOS loads such extensions only when **System Integrity Protection (SIP)** allows it. Step 2 below checks this for you; if it says SIP blocks unsigned kernel extensions, turn SIP off first.

### Turning SIP off (Intel Mac, macOS 11 to 15)

1. Apple menu  > **Shut Down**. Wait until the screen is black.
2. Press the power button and **immediately hold ⌘ Command + R** until the Apple logo or a spinning globe appears. Release the keys.
3. If asked, pick your user and type its password. You are now in **macOS Recovery** (a window with options such as "Reinstall macOS").
4. In the menu bar at the top, click **Utilities > Terminal**.
5. Type exactly this and press **Return**:
   ```
   csrutil disable
   ```
   If it asks "Turn off System Integrity Protection?", type `y` and Return. If it asks for a user name and password, type yours. It should end with "System Integrity Protection is off."
6. Type this and press **Return** to restart normally:
   ```
   reboot
   ```

**If your Mac runs Sequoia through OpenCore Legacy Patcher** (every Mac with a built-in FireWire port does), SIP is usually already relaxed enough. Run the check in step 2 first; if it still says STOP on SIP, do not change OpenCore's settings: tell us your OpenCore Legacy Patcher version and we will tell you what to do.

To turn SIP back on after the test: the same steps with `csrutil enable` instead of `csrutil disable` (after removing the driver).

## FireWire: never plug or unplug while anything is on

M-Audio's manual warns that plugging or unplugging a FireWire cable while the Mac or the Ozonic is on can permanently damage either port. Connect or disconnect the Ozonic **only with the Mac shut down and the Ozonic switched off**. Switching the Ozonic off and on with the cable left in place is safe.

The Ozonic takes its power from the FireWire cable (six-pin ports and Apple's Thunderbolt to FireWire adapter supply it). Only on a **four-pin** FireWire port, which carries no power, also plug in its 12 V power supply.

## Step by step

### Step 1 — Unpack the kit and open Terminal

1. Open **Finder**, click **Downloads** in the sidebar, and **double-click `ozonic-volunteer-kit.zip`**. A folder named **`ozonic-volunteer-kit`** appears next to it. Leave it there.
2. Open **Terminal**: press **⌘ Command + Space**, type `Terminal`, press **Return**. A window with a text prompt opens. Everything below is typed in this window: type (or paste) one line, then press **Return**.
3. Go into the kit's folder:
   ```
   cd ~/Downloads/ozonic-volunteer-kit
   ```
   (`~` is your home folder: the line means "go to Downloads/ozonic-volunteer-kit inside my home folder". Nothing is printed: that is normal.)

### Step 2 — Check the Mac

Keep the Ozonic **disconnected** (or connected but switched off) for now.

```
./ozonic-volunteer.sh check
```

Each line starts with **OK**, **WARN** or **STOP**. Fix every STOP line before going on (SIP: see above). A WARN that says the Ozonic or FireWire is not found yet is normal at this point.

### Step 3 — Install Riddle

1. In Finder, double-click **`OpenAudio-Riddle-0.1.0.dmg`** in Downloads. A window opens with the app and an Applications folder.
2. **Drag "OpenAudio Riddle" onto the Applications folder** in that window.
3. Close the window, then eject the disk: in the Finder sidebar, click the ⏏ next to "OpenAudio Riddle 0.1.0".

### Step 4 — Install the driver (the Ozonic still off)

1. In Finder, double-click **`OA-BeBoB-MAFW-0.7.1-modern.dmg`** in Downloads. A window opens showing **Install OA BeBoB MAFW.pkg**. Do not double-click it.
2. Back in Terminal (still in the kit's folder), type this **with a space at the end, and do not press Return yet**:
   ```
   ./ozonic-volunteer.sh install 
   ```
3. **Drag "Install OA BeBoB MAFW.pkg" from the disk window into the Terminal window.** Terminal adds its full path to the line, for example:
   ```
   ./ozonic-volunteer.sh install /Volumes/OA\ BeBoB\ MAFW\ 0.7.1\ Modern/Install\ OA\ BeBoB\ MAFW.pkg
   ```
   Now press **Return**.
4. It runs the check again, then asks **Password:**. Type your Mac password and press Return. **Nothing appears while you type** (no dots, no stars): that is normal.
5. Wait for "Done". If macOS shows a message about **blocked system software**, open  > **System Settings > Privacy & Security**, scroll down, click **Allow** next to the OpenAudio software, and type your password.

### Step 5 — Shut down, connect the Ozonic, start in this order

1.  > **Shut Down** (not Restart). Wait until the Mac is completely off.
2. With the Ozonic **switched off**, connect its FireWire cable to the Mac (or to the Thunderbolt adapter, already plugged into the Mac).
3. Switch the **Ozonic on**. Do not press the sustain pedal while doing so (the Ozonic reads the pedal at power-up).
4. Turn the **Mac on last**, and log in.
5. **Wait about one minute** after the desktop appears: the driver starts the Ozonic's firmware.

### Step 6 — Collect the report

1. **Quit every application that plays or records sound or uses MIDI** (music players, DAWs, browsers playing video). The test changes the sample rate a few times: keep speakers or headphones low.
2. Open Terminal again (⌘ Command + Space, `Terminal`, Return) and type these two lines, pressing Return after each:
   ```
   cd ~/Downloads/ozonic-volunteer-kit
   ./ozonic-volunteer.sh collect
   ```
   If you have a short audio cable, connect **OUT 3/4 to LINE IN 3/4** on the Ozonic first and use this second line instead (it also measures the real latency):
   ```
   ./ozonic-volunteer.sh collect --loopback
   ```
   For the loopback, Terminal needs microphone access first: **System Settings → Privacy & Security → Microphone → Terminal on**. Without it macOS gives the test programs silence, and the loopback reads nothing (the first volunteer's run, 2026-12-18). The driver, the control panel and Riddle never need it.
3. It takes about 3 minutes. The control panel and Riddle may open by themselves for a moment and close again: let them.
4. If it prints "The driver does not see the Ozonic yet": switch the Ozonic **off**, wait 5 seconds, switch it **on** (leave the cable connected), wait one minute, and run the `collect` line again.
5. At the end it prints the name of a zip on your **Desktop**: `ozonic-report-<date>.zip`.

### Step 7 — Send it back

Attach **`ozonic-report-….zip`** (from your Desktop) to the GitHub issue, with a few words: did sound play? did the control panel (**OA BeBoB MAFW** in Applications) and **OpenAudio Riddle** open and show the Ozonic? anything odd?

**Optional:** play something through the Ozonic (choose "Ozonic" as the output in  > System Settings > Sound) and try the panel and Riddle. In Riddle, **Receive** only reads the keyboard; **Send** writes to it — use Send only if you are happy to change the keyboard's presets.

## What the report contains

What the driver, CoreAudio and CoreMIDI report about the Ozonic, the panel's screenshots, the Ozonic's 20 presets as Riddle reads them, and the driver's log lines since startup (plus a crash report if the Mac crashed in the last 3 days). Your home folder, user name and computer name are replaced in every file. The Ozonic's FireWire ID stays (it identifies the unit, not you). It is plain text and pictures: double-click the zip to look inside before sending.

## If something goes wrong

- **The Mac restarts by itself or shows a crash screen (kernel panic):** shut it down, then start it holding **⇧ Shift** (Safe Mode: the driver does not load). Log in, open Terminal and type:
  ```
  cd ~/Downloads/ozonic-volunteer-kit
  ./ozonic-volunteer.sh uninstall
  ```
  Restart normally, then send us the newest file whose name contains `panic` from the folder `/Library/Logs/DiagnosticReports` (in Finder: Go > Go to Folder…, paste that path, Return).
- **To remove everything after the test:** the same two Terminal lines (`cd …` and `./ozonic-volunteer.sh uninstall`), then restart, and drag **OpenAudio Riddle** from Applications to the Trash.
