# Era Rack
A vocal effect for FL Studio (VST3, plus AU on Mac) with five presets:
Seal of Memories, Pain, Rascal 51, Protagonist, Kill Your Idols.

## Get the Mac download (free GitHub account, no coding)
1. On github.com, make a new repository.
2. "Add file > Upload files": drag in everything inside this folder, then commit.
3. Check that `.github/workflows/build.yml` is there. It is a hidden folder and can get skipped
   (Mac: press Cmd+Shift+. in Finder to show it). If missing, use "Add file > Create new file",
   type that exact path as the name, and paste the file's contents.
4. Open the Actions tab > "Build Era Rack". If no run started, press "Run workflow". Wait for it to finish.
5. Open the finished run and download **EraRack-Mac** under Artifacts.

## Install
- Mac: unzip twice. Copy `Era Rack.vst3` to `/Library/Audio/Plug-Ins/VST3`
  (and `Era Rack.component` to `/Library/Audio/Plug-Ins/Components` for AU).
  The build is not notarized, so if it is blocked, run in Terminal:
  `sudo xattr -cr "/Library/Audio/Plug-Ins/VST3/Era Rack.vst3"`
- FL Studio: Options > Manage plugins > Find installed plugins. Add Era Rack to your vocal's mixer insert.

## Using it
Set **Key** and **Scale** to match your beat first, then pick an era. Record dry, with the peaks
around -12 to -6 dB. Turn **Drive** and **Crush** down if it is too harsh. Echo follows your song tempo.
Presets are also in the wrapper's preset list.

## Note
Built with JUCE, which has its own license terms (juce.com) if you share or sell the plugin.
