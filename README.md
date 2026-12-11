# Lienzo Casero

Programa de diseño sencillo para usar en casa, inspirado en la forma de trabajar de Canva:
plantillas a la izquierda, lienzo en el centro y una barra arriba que cambia según lo que
tengas seleccionado. Está hecho en **C** con [raylib](https://www.raylib.com/) y funciona
sin internet en **Windows 10 y 11 (64 bits)**.

![Captura de Lienzo Casero](docs/captura.png)

## Qué se puede hacer

- **Plantillas**: 6 de ejemplo (cumpleaños, invitación, Navidad, lista de la compra,
  menú semanal, nota para la nevera) y las tuyas propias con "Guardar plantilla".
- **Textos** con tamaño, color y alineación. Doble clic para escribir.
- **Fuentes**: 45 gratuitas incluidas (Lobster, Pacifico, Bebas Neue, Playfair, Lato, Lora, Baskerville, Garamond, Roboto...),
  las de Windows y las que tú añadas (.ttf u .otf de fonts.google.com, dafont.com...).
  Una fuente añadida viaja dentro del diseño: al abrirlo en otro ordenador se instala sola.
- **Efectos de texto**: sombra, contorno, relieve 3D, grabado y neón, con color e intensidad.
- **Formas**: rectángulo (también con esquinas redondeadas), círculo, triángulo, estrella,
  corazón, pentágono, hexágono, octógono, rombo, cruz, flecha gruesa y bocadillo.
  Con relleno, borde (continuo, discontinuo o de puntos), transparencia, sombra y **relieve 3D**.
- **Líneas**: recta, discontinua, de puntos, flecha, **curva** y **a mano alzada** (botón "A mano":
  arrastra el ratón sobre el lienzo para dibujar; Esc o "Terminar" para acabar).
- **Marcos para rodear el diseño**: clásico con volutas, espirales, entrelazado, ondas, cuerda,
  solo esquinas y escalonado. Se pueden cambiar de color, grosor y tamaño de los adornos
  ("Rodear todo" los ajusta al borde del diseño).
- **Espirales y adornos**: espiral, doble espiral, volutas, separador, esquina, lazo, rizos y trenza.
- **Letreros**: cintas con pliegues, con picos, pergamino, cinta ondulada y etiqueta. El texto
  se escribe arriba, en "Texto del letrero", y sigue la curva (que se puede cambiar).
- **Color de fondo**: paleta completa y selector libre de color, igual que en el texto.
- **Dibujos**: 140 dibujos de colores en 10 temas (fiestas, amor, animales, comida, Navidad...).
  También se pueden abrir dibujos **SVG**, **EPS** y **AI** propios, por ejemplo los de vector4free.com o vecteezy.com.
  En la pestaña **Mis dibujos** eliges la carpeta donde los guardas (también valen los `.zip` tal cual se descargan)
  y salen con miniatura, un tema por subcarpeta. Se leen del ordenador: no se copian al programa ni se suben a ningún
  sitio, porque la licencia de esas webs no deja repartirlos.
  Al abrir un SVG puedes elegir: **entero**, **por partes** (cada bloque del dibujo es una
  capa que se mueve y se borra por separado) o **por partes y colores** (además, cada color
  es una capa a la que se le puede cambiar el color). Se respetan los recortes de Illustrator.
- **Importar PDF** (por ejemplo, un diseño descargado de Canva): cada foto, dibujo y texto
  sale como una capa suelta, y los textos se pueden reescribir. Menú *Archivo > Importar PDF*
  o arrastrando el PDF a la ventana.
- **Lápiz mágico** (para fotos y JPEG): toca o rodea un dibujo o un texto de la imagen y se
  separa del fondo como una capa nueva. Funciona también con fondos de degradado.
- **Editar textos de la imagen** (para JPEG): el programa lee de una vez todos los textos de
  la imagen con el lector de texto de Windows 10/11 y los marca con un recuadro. Pulsa encima
  de uno y escribe: el texto antiguo se borra (rellenando el hueco con el fondo, también su
  sombra) y el nuevo sale con la letra más parecida, el mismo tamaño, color, alineación,
  interlineado y espacio entre letras. Si falta alguno, arrastra para rodearlo.
- **Editar imágenes**: al seleccionar una imagen salen arriba sus herramientas:
  **Recortar** (rectángulo con esquinas que se mueven), **Recorte redondo** (círculo u óvalo),
  **Borrador** (borra zonas con un pincel; "Recuperar" las devuelve; "Deshacer trazo"),
  **Ajustar luz** (brillo, contraste, color, calidez, nitidez y viñeta), **Estilos** con vista
  previa (Vivo, Cálido, Frío, Antiguo, Drama, Suave, Blanco y negro, Noir), **Girar**, **Voltear**
  y **Tamaño y peso** (menos píxeles y JPG con la calidad que quieras, para una web o para
  mandarla; se ve lo que pesará antes de guardarla).
- **Unir en una imagen**: elige varias cosas (arrastrando un recuadro o con Mayús + clic) y
  pulsa "Unir en una imagen" para que queden como una sola foto.
- **Imágenes**: desde el ordenador, arrastrándolas a la ventana o pegándolas con Ctrl+V.
  Se guardan dentro del diseño, así que un `.lienzo` se puede pasar a otro ordenador.
- **Mover, cambiar de tamaño y girar** con el ratón. Imán para centrar en el lienzo.
- **Capas**: ver/ocultar, bloquear, subir, bajar, duplicar y borrar.
- **Deshacer y rehacer** (Ctrl+Z / Ctrl+Y).
- **Exportar** a PNG (para WhatsApp o redes) y a PDF (para imprimir).
- Tamaños listos: Instagram, historia, A4 vertical y horizontal, tarjeta, póster...

## Instalarlo en Windows

1. Descarga el instalador de la última versión en
   [Releases](https://github.com/VodafoneElche/canva_casero/releases/latest).
2. Ejecuta `LienzoCasero-0.15.0-instalador.exe`.
3. Windows puede avisar con "Windows protegió su PC" porque el programa no está firmado:
   pulsa **Más información** y luego **Ejecutar de todas formas**.

El instalador crea un acceso directo en el escritorio y en el menú Inicio, y hace que los
archivos `.lienzo` se abran con doble clic. Se desinstala desde *Configuración > Aplicaciones*.
Los diseños y plantillas de cada persona se guardan en `%APPDATA%\LienzoCasero`.

**Actualizaciones**: al abrirse, el programa mira en Releases si hay una versión nueva. Si la
hay, aparece abajo el botón "Actualizar a la versión...": baja el instalador, cierra el
programa y lo abre. También se puede buscar a mano en *Archivo > Buscar actualizaciones*.

Para publicar una versión nueva: subir el número en `CMakeLists.txt` (y en `assets/lienzo.rc`
e `installer/lienzo-casero.nsi`) y unir los cambios a `main`. GitHub Actions compila el
instalador y, si esa versión aún no está en Releases, la publica sola.

## Tamaño de las letras

En *Archivo > Tamaño de las letras* se elige **Normal**, **Grande** (el de serie) o **Muy grande**.
Agranda todo el programa: menús, botones y textos. Si la pantalla es pequeña, se ajusta para que quepa.

Los botones de arriba y los de la izquierda son pequeños y con dibujo, para dejar sitio al diseño
(como en CorelDRAW). Si dejas el ratón quieto encima de uno, sale un cartelito con su nombre y lo que hace.

## Atajos de teclado

| Atajo | Qué hace |
|---|---|
| Ctrl+Z / Ctrl+Y | Deshacer / rehacer |
| Ctrl+S / Ctrl+Mayús+S | Guardar / guardar como |
| Ctrl+O / Ctrl+N | Abrir / nuevo diseño |
| Ctrl+C / Ctrl+V / Ctrl+X | Copiar / pegar / cortar |
| Ctrl+D | Duplicar |
| Supr | Borrar lo seleccionado |
| Arrastrar en un hueco del lienzo | Elegir varios objetos a la vez (los que toque el recuadro) |
| Mayús + clic | Añadir o quitar un objeto de la selección |
| Ctrl+A | Elegir todos los objetos (menos los bloqueados) |
| Flechas (con Mayús. de 10 en 10) | Mover lo seleccionado |
| Ctrl+E / Ctrl+P | Exportar PNG / PDF |
| Ctrl+0 | Ajustar el lienzo a la ventana |
| Rueda del ratón o dos dedos en el pad | Mover el documento (con Mayúsculas: a los lados) |
| Ctrl + rueda, o pellizcar en el pad | Zoom |
| Botón derecho o Espacio + arrastrar | Mover la vista |

## Compilar desde el código

Hace falta CMake 3.16 o más nuevo y un compilador de C. raylib se descarga solo.

**En Windows** (con [MSYS2](https://www.msys2.org/) y su terminal *UCRT64*):

```sh
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake make
cmake -B build -G "MinGW Makefiles"
cmake --build build
```

**Desde Linux, para Windows** (así lo hace GitHub automáticamente):

```sh
sudo apt install mingw-w64 nsis
cmake -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake
cmake --build build-win
makensis -DEXE=$PWD/build-win/LienzoCasero.exe installer/lienzo-casero.nsi
```

**En Linux** (para probar):

```sh
sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev
cmake -B build && cmake --build build && ./build/LienzoCasero
```

## Cómo está organizado el código

| Archivo | Qué contiene |
|---|---|
| `src/main.c` | La ventana, los paneles, las barras y lo que pasa con el ratón y el teclado |
| `src/doc.c` | El diseño: elementos, capas, deshacer/rehacer y guardar/abrir `.lienzo` |
| `src/render.c` | Cómo se dibuja cada cosa, los tipos de letra y exportar a PNG/PDF |
| `src/templates.c` | Carpeta de plantillas y las plantillas de ejemplo |
| `src/ui.c` | Botones, deslizadores y casillas de texto |
| `src/svg.c` | Leer SVG y separarlos en partes |
| `src/eps.c` | Leer dibujos EPS (y .ai antiguos) y pasarlos a SVG |
| `src/mydraw.c` | "Mis dibujos": leer la carpeta de dibujos propios y hacer las miniaturas en segundo plano |
| `src/zipread.c` | Leer archivos .zip (para los dibujos que vienen comprimidos) |
| `src/update.c` | Buscar en GitHub si hay una versión nueva y bajar el instalador |
| `src/pdf.c` | Leer PDF y sacar sus imágenes, formas y textos |
| `src/magic.c` | Lápiz mágico y corregir texto |
| `src/jpeg.c` | Guardar imágenes en JPG con la calidad elegida (stb_image_write) |
| `src/platform.c` | Ventanas de Abrir/Guardar de Windows y archivos con tildes |
| `installer/` | Script del instalador (NSIS) |

## Próximos pasos

- PDF de varias páginas (ahora se abre la primera) y degradados dentro de los PDF.
- Retoques por zonas (aclarar solo una parte de la foto) y quitar manchas.

## Licencias de terceros

- raylib: licencia zlib/libpng.
- nanosvg (lectura de SVG): licencia zlib.
- stb_image_write (guardar JPG): dominio público / MIT.
- Dibujos: Twemoji, CC BY 4.0 (ver `assets/dibujos/LEEME.md`).
- Fuentes incluidas: SIL Open Font License 1.1 y Apache 2.0 (ver `assets/fonts/LEEME.md`).
