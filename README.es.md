<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="res/logo-dark.png">
    <img src="res/logo-light.png" alt="Re:Fine" width="640">
  </picture>

  <p align="center">
    <a href="README.md">English</a>
    •
    Español
  </p>
</div>

# Descripción

Re:Fine es un port nativo para PC de *Hatsune Miku: Project DIVA F* de PS3, hecho por recompilación estática.

El código PPU y los programas SPU del juego se traducen por adelantado a C++ con
[ps3recomp](https://github.com/sp00nznet/ps3recomp) y se compilan en un ejecutable de Windows. Un runtime
sustituye a las bibliotecas de sistema de la consola, y los gráficos de la RSX se traducen a Vulkan, con
Direct3D 12 como alternativa. La lógica original del juego se ejecuta sin cambios; Re:Fine añade lo que la
versión de PS3 no podía hacer, como cualquier tasa de fotogramas, resoluciones internas más altas y soporte para
mandos actuales.

> [!NOTE]
> Re:Fine está en desarrollo activo. Parte del trabajo solo existe en el árbol de desarrollo local y todavía no
> se ha publicado en este repositorio. Consulta [Estado del desarrollo](#estado-del-desarrollo).

# Instalación

> [!IMPORTANT]
> Re:Fine *no* incluye recursos con copyright, firmware ni claves, y no contiene código de descifrado. Necesitas
> tu propia copia del juego original.

> [!IMPORTANT]
> Re:Fine requiere Windows 10 u 11 (x64) y una GPU compatible con Vulkan o Direct3D 12. Por ahora se ha probado
> en pocos equipos.

### 1. Vuelca tu juego

Re:Fine es compatible con el disco norteamericano, BLUS31319 versión 01.00, sin actualizaciones. Vuélcalo en una
carpeta que contenga `PS3_GAME`. La [guía de inicio de RPCS3](https://rpcs3.net/quickstart) explica cómo.

También necesitas [RPCS3](https://rpcs3.net/) con su firmware instalado. El instalador lo usa una vez para
descifrar `EBOOT.BIN`.

### 2. Instala Re:Fine

Todavía no hay ninguna versión publicada. El instalador se puede generar desde este repositorio con
`tools\installer\build_setup.ps1`, como se explica en [docs/INSTALLER.md](docs/INSTALLER.md). Traduce y compila
el juego en tu PC, lo que tarda varios minutos.

Pulsa F1 durante el juego para abrir el menú de ajustes. Las opciones, la ubicación de los archivos y el soporte
de mods se describen en [docs/CONFIGURATION.md](docs/CONFIGURATION.md) (en inglés).

# Compilación

Para compilar Re:Fine desde el código fuente, lee las [instrucciones de compilación](docs/BUILD.md) (en inglés).

Las contribuciones son bienvenidas. El código generado nunca se edita a mano y no se puede subir nada del juego;
las reglas completas están en las instrucciones de compilación.

Re:Fine se desarrolla con ayuda de asistentes de programación con IA.

# Estado del desarrollo

Disponible en este repositorio:

- *Project DIVA F* jugable de principio a fin
- Cualquier tasa de fotogramas de 30 a 1000, ilimitada o igual a la del monitor; a 30 fps el juego no cambia
- Renderizadores Vulkan y Direct3D 12, resolución interna de hasta 2160p
- Menú de ajustes, soporte de mandos con SDL3 y mods que sustituyen archivos
- Un instalador que compila el juego en el PC del usuario

Implementado en local y aún sin publicar:

- *Project DIVA F 2nd* como un segundo ejecutable que se elige desde un launcher
- Canciones y charts de mods de *Mega Mix+*, con sus vídeos y récords aparte
- Instalar mods soltando un archivo comprimido o una carpeta sobre la ventana del juego
- Un launcher y un menú de ajustes rediseñados

Planeado:

- Ritmo de fotogramas más estable y menos uso de memoria
- Soporte para PCs de gama baja
- Una primera versión pública
- Linux y Steam Deck

Las limitaciones actuales están en [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md) (en inglés).

# Créditos

Re:Fine se basa en [ps3recomp](https://github.com/sp00nznet/ps3recomp) y adapta correcciones de
[ico-recomp](https://github.com/feanor-noldorin/ico-recomp) y del
[fork de ps3recomp de JonathanDC64](https://github.com/JonathanDC64/ps3recomp).
[RPCS3](https://rpcs3.net/) sirvió como referencia de comportamiento; no se incluye nada de su código. Las
bibliotecas y fuentes de terceros están en [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

El código propio de Re:Fine se publica con la [licencia MIT](LICENSE). Es un proyecto de fans sin relación con
SEGA ni con Crypton Future Media. Hatsune Miku y Project DIVA son marcas de sus respectivos propietarios.
