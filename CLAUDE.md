# OpenLogic

Reglas de trabajo del usuario. Mandan sobre cualquier cautela por defecto.

- **Abrir y cerrar OpenLogic: siempre permitido, sin preguntar ni avisar.** También a la fuerza, con proyectos abiertos o sin guardar. El usuario nunca tiene ahí un proyecto personal importante. Lo ha repetido varias veces (la última, el 30-12-2026): no volver a preguntarlo ni a buscar rodeos para no cerrarlo.
- **Proyectos (sesiones) de OpenLogic: crear, editar, mejorar o borrar cualquiera, sin preguntar**, también los que haya hecho el usuario: son solo pruebas. No incluye los `.logicx` originales del Escritorio, que son el material con el que se compara. Las pruebas las hace Claude, no el usuario.
- Estado y pendientes: `docs/resumen-cambios.md` (manda sobre los demás). Proyectos de Logic: `docs/formato-logicx.md` y `docs/logicx-campos.md`.
- Compilar con `compilar.ps1`; plug-ins, con `herramientas/efectos.sh` y `plugins/compilar.sh`; instalador, con `herramientas/empaquetar.py`.
- Commit local al terminar cada cambio. Subir a GitHub o publicar una versión, solo cuando lo pida.
