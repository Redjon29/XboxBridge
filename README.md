# XboxBridge
Laboratoire expérimental Windows x64. Aucun firmware, clé, jeu ou SDK propriétaire inclus. Ce projet ne lance pas encore de jeu Xbox et ne modifie pas l'identité de la machine.

## V1.0

Extraire l’artefact `XboxBridge-v1.0-win-x64` de GitHub Actions et double-cliquer sur `Tester.cmd`. Le testeur exécute les diagnostics V0.3, ouvre la fenêtre D3D12, puis affiche le rapport après fermeture de la fenêtre. `rapport.txt` contient les valeurs RGBA des pixels contrôlés et les codes de sortie. Si la vérification réussit, le testeur enregistre aussi l’image du GPU dans `triangle.bmp`. `XboxBridge.exe --triangle` lance uniquement la démo sur un GPU matériel compatible D3D12 FL12_0. Le ZIP contient `triangle-warp.bmp`, produit hors écran avec `XboxBridge.exe --triangle-capture triangle-warp.bmp`. La CI valide l’en-tête BMP ainsi que des pixels cyan, rouge et noir dans le fichier.

`Tester.cmd --warp` lance les mêmes étapes de diagnostic, de chargement du module invité et de vérification du rendu avec WARP, en mode hors écran et sans pause. Il produit `rapport.txt` et, si le rendu est valide, `triangle.bmp`. La CI lance ce testeur depuis une copie du package, puis répète l’essai avec le module invité volontairement absent pour vérifier le code d’échec et le rapport.

Deux triangles indexés sont dessinés sur fond noir avec `DrawIndexedInstanced` et un tampon de profondeur D32_FLOAT. Le triangle cyan est soumis en premier et le triangle rouge, plus éloigné, en second. Le rouge apparaît à droite du cyan, tandis que le test de profondeur `LESS` doit préserver le cyan dans leur zone de recouvrement. Avant la présentation Win32, la même image est copiée vers un tampon de lecture. Après attente de la fence, le programme vérifie trois pixels dans le recouvrement, un pixel propre à chaque triangle et trois pixels sur le fond, tous éloignés des bords. Il contrôle aussi la couleur et la couverture géométrique de chacun des 230 760 pixels, avec une tolérance d’un pixel pour les comparaisons aux bords des triangles. La largeur de 641 pixels force un remplissage en fin de ligne dans le tampon de lecture. Le test `XboxBridge.exe --triangle-test-warp` utilise le même rendu et la même vérification sur une cible hors écran avec le rasteriseur logiciel WARP. Il fonctionne en CI sans fenêtre ni GPU physique. Le second test CI, `XboxBridge.exe --triangle-depth-control`, désactive le test de profondeur et vérifie que le rouge recouvre le cyan dans la zone commune. Les deux tests vérifient également les zones propres à chaque triangle et le fond noir. Le test `XboxBridge.exe --triangle-repeat-warp` vérifie huit images en alternant les deux réglages de profondeur, en réutilisant la même cible, la même mémoire de lecture et les objets de commande. Chaque image est vérifiée après sa propre fence, avant de réinitialiser les commandes pour l’image suivante. Trois horodatages D3D12 par image mesurent le rendu et la copie des pixels sur la file de commandes, en microsecondes. Le test vérifie l’ordre des horodatages sans imposer de seuil de vitesse. `XboxBridge.exe --triangle-profile` effectue la même mesure hors écran sur un GPU matériel compatible D3D12 FL12_0. Les mesures WARP correspondent au rasteriseur logiciel.

### Validation V0.4 sur matériel Windows

Le rapport de test V0.4 sur Ryzen 7 7800X3D et Radeon RX 6800 XT (D3D12 FL12_0) confirme les six valeurs RGBA attendues. Les trois pixels du triangle sont cyan (0, 255, 255, 255) et les trois pixels du fond sont noirs (0, 0, 0, 255). Le test du triangle, le transfert GPU de 4096 octets, l’analyse des imports et les tests du module invité se terminent tous avec un code de sortie de 0.

### Comparaison des exemples publics Microsoft

| Étape | Xbox GDK SimpleTriangle | PC SimpleTriangleDesktop |
| --- | --- | --- |
| Création du périphérique | `D3D12XboxCreateDevice` avec des paramètres Xbox | `D3D12CreateDevice` |
| Géométrie | Tampon de sommets statique et pipeline D3D12 | Tampon de sommets statique et pipeline D3D12 |
| Présentation | `PresentX` sur la file de commandes | Chaîne DXGI via `CreateSwapChainForHwnd`, puis `Present` |

XboxBridge utilise les interfaces PC avec une géométrie indexée. Le test valide le rendu Windows et la copie des pixels. Aucun binaire Xbox n’a été exécuté.

Sources Microsoft [catalogue](https://github.com/microsoft/Xbox-GDK-Samples/blob/main/gdk-samples-list.md), [Xbox](https://github.com/microsoft/Xbox-GDK-Samples/blob/main/Samples/IntroGraphics/SimpleTriangle/DeviceResources.cpp), [PC](https://github.com/microsoft/Xbox-GDK-Samples/blob/main/Samples/IntroGraphics/SimpleTriangleDesktop/DeviceResources.cpp), [lecture D3D12](https://learn.microsoft.com/en-us/windows/win32/direct3d12/readback-data-using-heaps), [horodatages D3D12](https://learn.microsoft.com/en-us/windows/win32/direct3d12/timing).

## Tests conservés de la V0.3
- Diagnostic GPU et transfert de 4096 octets.
- Analyse statique des imports PE32+ du module BridgeGuest.dll.
- BridgeHost charge le module synthétique BridgeGuest.dll compilé séparément avec le chargeur standard Windows.
- ABI v1 : horloge, journal, lecture/écriture d'une zone de 256 octets; validation des limites et rejet des versions incompatibles.
- Tests positifs et négatifs automatisés. Runtime C++ statique.
Le contrat est propre à XboxBridge, pas celui de Microsoft. La DLL est du code natif Windows de confiance, exécuté dans le même processus; ce n'est pas un bac à sable et ne doit pas être remplacée par un binaire inconnu. Les services sont des callbacks, pas une interception d'appels système Xbox.

## Validation précédente
V0.1 : test physique Ryzen 7 7800X3D, RX 6800 XT, FL12_0, GPU PASS.
V0.2 : analyse du propre exécutable de test, 84 imports, GPU PASS. Aucun exécutable Xbox testé.
BridgeInspect accepte un PE AMD64 standard de 256 Mio maximum, sans l'exécuter; pas de prise en charge des formats propriétaires ou imports différés.

## Compilation
```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
