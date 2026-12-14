oUnZe test programs (libounze). Folder: sdmc:/switch/ounze-test/

chain_a.nro / chain_b.nro   Can one homebrew program start another? Open chain_a from the homebrew menu, press A.
                            chain_b should open; press A there to go back to chain_a. B quits to the homebrew menu.
                            An empty file chain-auto.txt in this folder runs 5 rounds by itself.
                            Results: chain-results.txt. Logs: chain_a.log, chain_b.log, logs/.
hellovk.nro                 Vulkan (OunceVK) for 4 seconds, then a clean exit. Did the console crash after it
                            returned to the homebrew menu? The last line of logs/exit-trace.txt tells how far it got.
hellovk-sdl.nro             The same through SDL2's Vulkan support.
glinfo.nro                  Which OpenGL / OpenGL ES versions the console offers. Answer in glinfo.txt.

Test switches (empty files in this folder): hellovk-no-ui.txt, hellovk-leak.txt, hellovk-relaunch.txt,
no-relaunch.txt, no-chain.txt, exit-release-layer.txt, exit-skip-dtors.txt, exit-kill.txt.
See README.md of libounze (engines/libounze in the oUnZeDoom repository) for what each one does.
