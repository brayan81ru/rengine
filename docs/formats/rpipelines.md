# Lista de pipelines (`Pipelines.rpipelines`) y `Pipelines.txt`

Diseño: [pipeline-cache.md](../architecture/pipeline-cache.md). Layouts: `PipelineSetFormat`, `PipelineSetSection` y `PipelineSetProgram`.

## `Pipelines.rpipelines`

Magic `RPPS`, versión 1. Contenedor, versionado y validación común: [README.md](README.md). Está en la raíz de los assets cocinados, sin entrada en el manifiesto. Es igual para todas las GPU.

| Sección | Tipo | Elemento | Stride | Obligatoria |
|---|---|---|---|---|
| `Programs` | 1 | `PipelineSetProgram` | 16 | Sí, entre 1 y `kMaxPrograms` (16384) |
| `Options` | 2 | `MaterialOption` | 12 | Si algún shader tiene opciones |
| `Strings` | 3 | bytes | 1 | Sí (nombres) |

Todas con `m_index` 0 y `kFlagRequired`.

- El nombre del shader no está vacío. Las opciones de un programa son todas las de su shader, por nombre estrictamente creciente.
- Los rangos de opciones van seguidos, en el orden de los programas, y cubren la sección.
- No hay dos programas con el mismo shader y las mismas opciones.
- Orden: de más a menos materiales que lo usan y, a igualdad, por shader y opciones. El lector no puede comprobarlo.

El cooker los saca de los `.rmat` master (las instancias no aportan) y de `Pipelines.txt`. Sin programas no escribe el archivo y borra el anterior. Un shader sin registrar, una opción desconocida en `Pipelines.txt` o un SPIR-V que no está en `--shaders` dan un aviso; los dos primeros dejan fuera el programa. Con el SPIR-V ausente el programa se conserva, para que la salida no dependa de esa carpeta.

## `ProjectSettings/Pipelines.txt`

Programas que ningún material cocinado tiene (ver `MaterialProgramList`). Opcional, UTF-8, máximo 1 MiB, un programa por línea:

```
# Comentario
Core_PBR
"My Shader" MATERIAL_WIND=1 MATERIAL_QUALITY=2
```

Las opciones que faltan toman su valor por defecto. Un nombre con espacios o `#` va entre comillas; no hay escapes. Una línea mal escrita hace fallar el cocinado y dice su número.
