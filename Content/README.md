# Contenido del motor

Lo que el motor da a todos los proyectos, con rutas lógicas bajo `Engine/`. No se copia en los `Assets/` de cada uno: el cooker lo cocina junto al proyecto (`--engine-content`) y se copia junto a `AssetCooker` y `Editor` al construir. En una exportación solo viaja lo que alguna escena o material usa. Por ahora solo imágenes; los materiales aún no pueden nombrarlas.

| Archivo | Asset | Origen |
|---|---|---|
| `Engine/Sky/DefaultSky.hdr` | `Engine/Sky/DefaultSky.dds`, el cielo por defecto | `TextureDefaultSkybox.hdr` del editor de referencia (`ReallityEngineC++/Resources/Default Assets`), aportado por el propietario del proyecto |
