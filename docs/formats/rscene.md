# `.rscene` y `.rprefab`

Escena y prefab. A diferencia de los demás formatos, no se generan desde una fuente: el archivo que guarda el motor es el que lee el juego, y el cooker solo lo comprueba y lo copia. Por eso el contenido debe sobrevivir a los cambios de los componentes, y la versión del contenedor no debe cambiar casi nunca.

Contratos: `RealityCore/Formats/SceneFormat.h`, `SceneSection.h` y `RealityEngine/Serialization/`.

## Contenedor

Es el de [README.md](README.md#contenedor), con magic `RSCN` (escena) o `RPFB` (prefab) y versión 1.

| Sección | Tipo | Elementos |
|---|---|---|
| `Dependencies` | 1 | `AssetId`, estrictamente crecientes y sin ceros. No existe si no hay ninguna |
| `Archive` | 2 | Bytes: un archivo de reflexión (`ArchiveHeader`) con un `engine::SceneData` |

Las dos tienen `m_index` cero y `kFlagRequired`. `Dependencies` tiene todos los assets que el archivo nombra, prefabs incluidos, para que el manifiesto no tenga que entender el resto.

## Contenido

`SceneData` es plano, así que la jerarquía no tiene límite de profundidad.

| Campo | Contenido |
|---|---|
| `Entities` | Id, padre, transform (local, movilidad y capa) y, si es la raíz de una instancia, su posición en `Instances` |
| `Components` | Una tabla por tipo: nombre, posiciones de sus entidades y un archivo de reflexión con un `std::vector<T>` |
| `Instances` | Prefab de cada instancia y sus overrides |

Reglas, que el lector comprueba (`InvalidFile`):

- Los ids no son cero ni se repiten.
- Los padres van antes que los hijos, y los hermanos en su orden. Un padre que no está en la lista solo puede ser una entidad de una instancia anterior.
- Sin transform no hay padre y el transform es el por defecto.
- Cada instancia se usa una vez, en el orden de las entidades, y su raíz tiene transform y no está en ninguna tabla.
- Las tablas van ordenadas por nombre de tipo, no están vacías y sus posiciones son estrictamente crecientes.
- Los overrides de una misma entidad van juntos, ordenados por tipo, componente y propiedad, sin repetidos.
- En un prefab la primera entidad tiene transform y no tiene padre, y las demás con transform descienden de ella.

Guardar el mismo contenido da los mismos bytes en todas las plataformas: las raíces se ordenan por id, los números se guardan por sus bits y los ids de una escena no dependen del orden de creación.

### Sombras

Dos valores de la escena deciden qué proyecta sombra y cuánto cuesta (ver [shadows.md](../architecture/shadows.md)):

| Valor | Dónde | Efecto |
|---|---|---|
| `CastShadows` | `MeshComponent` | Si la malla proyecta sombra. Sus materiales Blend no lo hacen nunca |
| `CastShadows` | `DirectionalLightComponent` | Si la luz da sombra. Solo la tiene la más brillante de las que lo piden |
| `CastShadows` | `PointLightComponent`, `SpotLightComponent` | Si la luz da sombra. Sin ella atraviesa las paredes |
| Movilidad | Transform de la entidad | La sombra de lo que es `Static` o `Stationary` se guarda entre frames. Moverlo sigue siendo correcto, pero obliga a redibujarla. La de lo `Movable` se dibuja en cada frame |

Un archivo anterior a `CastShadows` no tiene la propiedad y toma su valor por defecto, `true`.

### Luces puntuales y focales

| Propiedad | Componente | Contenido |
|---|---|---|
| `Color` | Ambos | Lineal. Multiplica la intensidad |
| `Intensity`, `Unit` | Ambos | En `Lumen` o `Candela` (enum `LightUnit`) |
| `Range` | Ambos | Metros donde la luz se apaga |
| `SourceRadius` | Ambos | Metros: tamaño de la fuente, para la penumbra |
| `MaxDistance` | Ambos | Metros hasta la cámara a los que la luz ya se ha fundido. 0: sin límite |
| `MaxShadowDistance` | Ambos | Lo mismo, solo para su sombra. 0: sin límite |
| `InnerAngle`, `OuterAngle` | `SpotLightComponent` | Grados desde el eje del cono |
| `IsFocused` | `SpotLightComponent` | Con lúmenes, si el cono concentra la luz |

Un archivo anterior a las dos distancias toma su valor por defecto, 0.

La posición, la dirección (`-Z`) y la movilidad son las del transform de la entidad.

## Identidad y referencias

Cada entidad guardada tiene un `SceneEntityId` que no cambia. Un componente referencia a otra entidad solo con `EntityReference`; el cargador lo encuentra también dentro de arrays y structs.

Las entidades de una instancia toman `Derive(instancia, local)`: FNV-1a de 64 bits de los 8 bytes de cada id en little-endian (1 si da cero). La raíz toma el id de la instancia. Con prefabs dentro de prefabs se aplica una vez por nivel. Las referencias internas del prefab se traducen igual.

## Prefabs y overrides

Un prefab puede contener instancias de otros, sin ciclos. Si su primera entidad es una instancia, es una variante. Para el mundo, la instancia exterior es una sola: las interiores no conservan su propio enlace.

| Override | Contenido |
|---|---|
| `SetProperty` | Ruta de la propiedad (`Local.Position`, `Mesh.Value`) y su valor. Un array es un solo valor |
| `AddComponent` | El componente entero |
| `RemoveComponent` | El nombre del componente |
| `RemoveEntity` | La entidad, con sus descendientes. No la raíz |

`m_entity` es el id dentro del prefab. Los ids de las referencias en los valores son los del archivo que tiene el override. El transform de la raíz no usa overrides: se guarda entero en la entidad.

Lo que no está en un override sigue al prefab cuando este cambia. Lo que un override nombra y ya no existe (entidad, componente, propiedad o una propiedad que cambió de tipo) se salta con un aviso y se pierde al volver a guardar. Una entidad añadida cuyo padre desapareció del prefab pasa a colgar de la raíz del prefab (dentro de un prefab) o queda sin padre (en una escena), también con aviso.

Una instancia no puede expresar que una entidad del prefab cambie de padre o de orden, ni que gane o pierda el transform: guardar da `UnsupportedPrefabChange` y la salida es `PrefabLinks::Unpack`.

## Carga

`SceneLoader` es todo o nada: expande los prefabs y comprueba componentes, ids y transforms antes de tocar el `World`. Un componente de un tipo no registrado se salta con un aviso por tipo, y se pierde si después se guarda. Un tipo con una versión más nueva que la registrada da `NewerVersion`.

Para que un archivo no pueda pedir memoria sin límite, `sys.Scene.MaxEntities` (1000000) limita las entidades ya expandidas y `sys.Scene.MaxPrefabDepth` (64) el anidamiento.

## Cooker

Copia el archivo a la misma ruta, comprueba el contenedor y pone las dependencias en el manifiesto. No lee el archivo de reflexión. Falla si una dependencia no está entre los assets cocinados.
