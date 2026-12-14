# Emoji Keyboard (Qt6 / DTK6)

Paleta de emojis al estilo de un teclado virtual para Deepin y otros escritorios
Linux con X11. Es un port nativo en C++ (Qt 6 + DTK 6) de
[emoji-keyboard](https://github.com/OzymandiasTheGreat/emoji-keyboard), que estaba
hecho con Electron, Angular y Python.

## Funciones

| Función | Cómo |
|---|---|
| Paleta por categorías (Recientes, Personas, Naturaleza…) | `Super+.` o *Paleta* en el icono de la bandeja |
| Búsqueda por nombre, `:código:` o emoticono | `Ctrl+Super+F`, o *Buscar* en la bandeja o la barra de título |
| Clic en un emoji → se escribe en la aplicación activa | La paleta sigue abierta, como un teclado en pantalla |
| Teclado en la búsqueda | `↑`/`↓` (`RePág`/`AvPág`) para elegir y `Intro` para escribir |
| Expansión al escribir | `:heart:` → ❤️ al cerrar los dos puntos; `:)`, `<3`… al pulsar espacio |
| Recientes | Los últimos 50, guardados en `~/.config/emoji-keyboard-dtk/recent.json` |
| Preferencias | Escribir o copiar, expansión on/off, pestañas compactas, tema de emojis (Blobmoji, Emoji Two, Noto, OpenMoji, Twemoji o la fuente del sistema), tono de piel, tema claro/oscuro, icono de la bandeja y atajos |
| Terminales | Se detectan y se pega con `Ctrl+Shift+V`. Como en el original, también puedes mantener `Shift` pulsado al hacer clic |
| Portapapeles | Se restaura tras escribir el emoji |
| Idiomas | Inglés y español |

Las preferencias se guardan en `~/.config/emoji-keyboard-dtk/settings.ini` con el
mismo formato `[PREFERENCES]`/`[HOTKEYS]` que el original.

## Compilar

Dependencias (Deepin 25 / Debian):

```sh
sudo apt install cmake ninja-build g++ qt6-base-dev qt6-svg-dev qt6-tools-dev \
    libdtk6widget-dev libdtk6gui-dev libdtk6core-dev libx11-dev libxtst-dev libxkbcommon-dev
```

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/emoji-keyboard-dtk          # funciona sin instalar: usa assets/ del código fuente
sudo cmake --install build          # /usr/local/bin + /usr/local/share/emoji-keyboard-dtk
```

Para actualizar las traducciones después de cambiar textos:
`cmake --build build --target update_translations` y editar
`translations/emoji-keyboard-dtk_es.ts`.

## Línea de órdenes

La aplicación es de instancia única. Al ejecutarla otra vez, la orden se envía a
la instancia que ya está en marcha:

```sh
emoji-keyboard-dtk                # arranca en la bandeja
emoji-keyboard-dtk --palette      # muestra u oculta la paleta
emoji-keyboard-dtk --search       # muestra u oculta la búsqueda
emoji-keyboard-dtk --preferences
emoji-keyboard-dtk --quit
```

Si un atajo está ocupado por otra aplicación, se muestra un aviso. En ese caso
puedes elegir otro en Preferencias, o crear un atajo personalizado en el Centro
de control de Deepin que ejecute `emoji-keyboard-dtk --palette`. Ten en cuenta
que en Deepin `Ctrl+Super+Space`, el atajo por defecto del original, ya lo usa
el sistema.

## Cómo funciona

- `src/x11/globalhotkey.*`: atajos globales con `XGrabKey`, en una conexión X
  propia (funciona con los plugins `xcb` y `dxcb`).
- `src/x11/keyboardmonitor.*`: la extensión X RECORD escucha el teclado sin
  capturarlo, en un hilo aparte. Es lo que usa la expansión de `:códigos:`.
- `src/x11/output.*`: escribe el emoji. Lo pone en el portapapeles, devuelve el
  foco a la ventana anterior (`_NET_ACTIVE_WINDOW`) y simula `Ctrl+V` con XTest.
  Antes sincroniza la conexión X de Qt para que la aplicación no pegue el
  contenido anterior. Las teclas sintéticas se marcan para que el monitor no
  las confunda con lo que escribe el usuario.
- Los SVG de los emojis se leen de `share/emoji-keyboard-dtk/emoji/<tema>`
  (también se puede indicar con la variable `EMOJI_KEYBOARD_DATA`). Los datos y
  los iconos van incrustados en el binario.

### Limitaciones

Solo funciona en sesiones **X11**. En Wayland, escribir en otras ventanas, los
atajos globales y la expansión no están disponibles: se copia al portapapeles en
su lugar. Para abrir la paleta en Wayland, usa un atajo del sistema que ejecute
`--palette`.

## Licencias y créditos

Código bajo GPL-3.0-or-later, como el proyecto original de
[Ozymandias (Tomas Ravinskas)](https://github.com/OzymandiasTheGreat/emoji-keyboard).
Datos de emojis de [emoji-data](https://github.com/iamcal/emoji-data) (MIT).
Imágenes:
[Blobmoji](https://github.com/c1710/blobmoji) (Apache-2.0),
[Emoji Two](https://emojitwo.github.io/) (CC-BY-4.0),
[Noto Emoji](https://github.com/googlefonts/noto-emoji) (Apache-2.0),
[Twemoji](https://github.com/twitter/twemoji) (CC-BY-4.0) y
[OpenMoji](https://github.com/hfg-gmuend/openmoji) (CC-BY-SA-4.0).
