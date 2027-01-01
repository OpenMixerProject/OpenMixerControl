# OpenMixerControl

Control software for digital mixing consoles (Behringer X32, Midas M32, Behringer WING): C++23, LVGL 9.5, GUI designed in EEZ Studio. The X32 has a slow CPU without FPU (i.MX253), so drawing and meter code has to be cheap.

## How we build together

These principles are the same in OpenMixerControl, OpenAudioDSP, OpenAudioFPGA, OpenX32 and OpenWING.

We build mixing consoles as a hobby: to have fun, make something cool and understand how it works. AI takes the typing off our hands. People choose what gets built and can explain how it works.

- Before a larger change (a new design, many files, or a choice with real alternatives), describe goal, approach and affected files in a few sentences and get an OK from the person you work for. Start small fixes directly.
- Build on what is there. Use the existing functions, fields and enums before you add new ones, and say why if something new is needed. Change existing functions in place and keep names, order and comments that are still true, so that the diff shows only what is new. Rewriting working code is a decision of its own.
- Write clear source code. Use descriptive names instead of bare numbers, and address the same thing the same way everywhere, so that a search finds every place.
- One topic per commit and per pull request. Separate refactoring, new behaviour and design. Split a change that nobody can review in one sitting into steps that build and work on their own.
- Look for existing work first: open pull requests, recent branches and the [Ticketsystem](https://github.com/OpenMixerProject/Ticketsystem/issues). Offer to continue it instead of building it twice.
- Change behaviour that users notice only when it was asked for, and name it in the summary.
- State the purpose of a change in one or two plain sentences in the commit message, with the ticket URL if there is one. Say when AI wrote a substantial part.
- Explain tables, magic numbers and hardware behaviour in a short comment. Describe what the code does and why, not what was avoided or how the change came about.
- Before you finish, read the whole diff as a reviewer: remove helpers with one caller, unused members, cases that cannot happen and leftovers of earlier attempts.
- Tell the person you work for how the difficult parts work and what was not tested, for example "not tested on hardware".
- Give notes for issues, pull requests and review replies, and let people write that text themselves. We do not post unedited AI text.

## Architecture

- Values live in Mixerparameters (`mixerparameter.*`, defined in `config.cpp`). Read and write them through `config`, and never keep a second copy.
- Page base class (`page.*`, `pagebindings.h`), parameter system (`config.*`, `mixerparameter.*`) and surface binding (`surface*`) are the foundation of everything else. Solve the need of one page in that page. Propose a change of the foundation separately, when a second place needs it.
- Not every channel has a gate, lowcut, EQ or sends: check with `helper->HasGate()`, `helper->HasLowcut()` and similar. `GetFloat()`, `HasParameterChanged()` and others take the index of the instance, usually the channel.
- Packets to the DSPs and registers of the FPGA are defined together with OpenAudioDSP and OpenAudioFPGA. Change both sides together and name the matching commit.
- `Doc/Add new effects.md` lists the steps for a new effect.
- Prefer code that is easy to read over short code: no nested `?:`, named variables instead of long nested calls, member functions instead of lambdas unless an API needs a callback.

## GUI pages

- One class per page in `src/page-<name>.h`, derived from `Page`, registered in `CtrlClient::InitPagesAndGUI()`.
- `OnInit()` prepares widgets once, `OnShow()` binds the encoders, `OnChange()` updates widgets, `OnUpdateMeters()` runs very often and only touches what has changed.
- Bind display encoders to Mixerparameters with `config->SurfaceBind()`. Use `SurfaceBindCustom()` only for functions without a Mixerparameter.
- The Mute-Group-Mode borrows the encoders of every page. Check `AreEncodersOccupied()` before you change a binding or an encoder label.
- `OpenX32Gui.eez-project` is the source of the layout, `src/eez/` is exported from it with EEZ Studio. Change the project, not the export, and commit both together. If you cannot run EEZ Studio, list what has to be changed there.
- Keep static layout, colours and fonts in the EEZ project. Draw in C++ only what is dynamic, such as curves.

## Build and test

- `bash compile.sh TARGET_PC_SDL2` builds the simulator (needs `libsdl2-dev`), `bash compile-docker.sh TARGET_XM32` builds for the X32. If the first build of a fresh clone misses `lv_conf.h`, run it again.
- `./build/pc_sdl2/omc --test` runs the doctests. They are at the end of the `.cpp` file they test.
- `./build/pc_sdl2/omc -b` starts the simulator, port 8080 serves the web interface with display, buttons and encoders.
- After a GUI change, operate the page in the simulator: another channel, a bus or matrix, Up/Down to both ends and back, Utility, Mute Grp on and off, leaving and re-entering the page. Doctests do not cover pages.
- The simulator has no audio, DSP or surface.
- `pre-commit run --all-files` formats the code. Setup once per clone: `pipx install pre-commit && pre-commit install`. `src/eez/` and `lib/` are excluded.
