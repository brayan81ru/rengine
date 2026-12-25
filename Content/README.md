# Contenido del motor

Lo que el motor da a todos los proyectos, con rutas lógicas bajo `Engine/`. No se copia en los `Assets/` de cada uno: el cooker lo cocina junto al proyecto (`--engine-content`) y se copia junto a `AssetCooker` y `Editor` al construir. En una exportación solo viaja lo que alguna escena, malla o material usa. Admite imágenes, materiales (`.rmaterial`, no instancias), que nombran las texturas del motor por su ruta, y modelos sin materiales propios.

`Engine/Materials/DefaultGrid.rmat` (`core::EngineContent::kDefaultMaterial`) es lo que muestra un objeto sin material: una repetición de sus UV es 1 m.

| Archivo | Asset | Origen |
|---|---|---|
| `Engine/Sky/DefaultSky.hdr` | `Engine/Sky/DefaultSky.dds`, el cielo por defecto | `TextureDefaultSkybox.hdr` del editor de referencia (`ReallityEngineC++/Resources/Default Assets`), aportado por el propietario del proyecto |
| `Engine/Textures/DefaultGrid.png` | `Engine/Textures/DefaultGrid.dds`, cuadrícula de 1 m | `TextureGrid.png` del editor de referencia (`ReallityEngineC++/Resources/Default Assets/Textures`), obra del autor |
| `Engine/Materials/DefaultGrid.rmaterial` | `Engine/Materials/DefaultGrid.rmat`, el material por defecto | Escrito para el motor |
| `Engine/Preview/Ground{12,48,192,768}.obj` | `Engine/Preview/Ground*.rmesh`, suelos de las previsualizaciones, con las UV en metros | `Content/Generators/generate_preview_ground.py` |
