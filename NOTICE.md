# Sport HUD credits

[ryseek](https://github.com/ryseek) developed Sport HUD, including its gauge layouts, telemetry integration and NBT Manager controller. The G30 display code was developed in the ryseek fork, starting with the [native cluster display](https://github.com/ryseek/Supra-iDrive6-Android-Auto/commit/4ce1cbed3d142b4ad941683794fa744695350d2f) and later adding [windshield HUD support](https://github.com/ryseek/Supra-iDrive6-Android-Auto/commit/677208b11b5cf64c9446bffa412dcadb91da8e8a).

## NBT-AAD components

The renderer uses the J29 route guidance template [contributed by dn00 to NBT-AAD](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto/commit/001f4d81e39693fdfab44404ec4d1faa16ab9fe2). It supplies the messages used to start and end a guidance session. The build includes it as [guidance/graph_template.hpp](https://github.com/ryseek/Supra-iDrive6-Android-Auto/blob/677208b11b5cf64c9446bffa412dcadb91da8e8a/milestone-7/src/cluster/guidance/graph_template.hpp).

The following notice applies to the guidance template.

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)

See [LICENSE.md](LICENSE.md) for the PolyForm Noncommercial License 1.0.0.
