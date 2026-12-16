# AISLE 0 · Compilare pentru Windows x64

Pentru a juca, descarcă [installerul Alpha Demo](https://github.com/meradarius299/AISLE-0/releases/latest/download/AISLE_0_Setup.exe). Pașii de mai jos sunt pentru dezvoltarea jocului.

## Compilare locală

Folosește Visual Studio cu **Desktop development with C++**, Windows SDK, CMake 3.20 sau mai nou și Ninja. Proiectul include bibliotecile GLFW, GLEW și GLM în `OpenGL_dev_libs`. Ai nevoie de un driver video cu OpenGL 4.1.

Rulează din **x64 Native Tools Command Prompt for VS**, în rădăcina proiectului.

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
build\OpenGL_Project_Core.exe --smoke-test
build\OpenGL_Project_Core.exe
```

Testul pornește motorul într-o fereastră ascunsă și redă meniul și cadre din cele opt scene ale turului. Compilarea locală citește resursele din directorul proiectului.

## Installer și versiuni noi

Scriptul de distribuție folosește Python 3.11 sau mai nou, instrumentele CMake și Ninja din Visual Studio și compilatorul C# din .NET Framework 4.x.

1. Pentru o actualizare, păstrează în `Actualizari\Windows` arhiva de bază și cel mai recent patch cumulativ, dacă există. Pe un calculator nou, descarcă aceste arhive din [ultima versiune](https://github.com/meradarius299/AISLE-0/releases/latest) înainte de compilare. Fără istoricul local, numerotarea reîncepe de la v0001.
2. Rulează `Creeaza-update.cmd`. Scriptul compilează jocul, verifică modificările și generează `Distribuire\AISLE_0_Setup.exe` și catalogul `Actualizari\Windows\updates.json`. Pentru o nouă bază completă, rulează după compilare `python tools\package_windows.py cmake-build-distribution\AISLE_0.exe --full`.
3. Testează installerul într-un folder gol. Verifică numărul versiunii din catalog și fișierele enumerate în `full` și, dacă există, în `patch`.
4. Încarcă într-un draft GitHub Releases installerul, catalogul și **toate** arhivele indicate de catalog, inclusiv baza folosită de patch. Păstrează numele fișierelor. Publică versiunea ca **Latest** după ce încărcările sunt complete.

La pornire, `Maintenance.exe` citește [catalogul public](https://github.com/meradarius299/AISLE-0/releases/latest/download/updates.json) configurat în [Installer/updates.txt](../Installer/updates.txt). O versiune mai mare declanșează notificarea. Un patch cumulativ este suficient pentru o instalare pe aceeași bază. Schimbarea bazei cere descărcarea arhivei complete. Installerul verifică sumele SHA-256 înainte de instalare.

Dacă distribui o versiune derivată, configurează adresa propriului catalog în `Installer/updates.txt` înainte de a crea installerul.
