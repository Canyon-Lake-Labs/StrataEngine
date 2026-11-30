# Projects and scenes
A project is a folder with `<name>.strataproj` (JSON) and `Assets/{Audio,Models,Scenes,Scripts,Textures}`. The project file records the name and start scene. Scenes are `.strscene` JSON: scene settings (gravity, floor, ambient, sky) plus a flat object list with transforms, parent ids and components. Meshes: `builtin:cube|sphere|cylinder|plane` or an `.obj` under Assets. Templates: `empty`, `basic`, `first_person`, `third_person`, and `test_chamber` ("Strata Test Chamber").

Mesh import currently supports engine primitives and Wavefront `.obj`. FBX, glTF, and GLB are planned, not implemented; do not treat them as supported yet. Textures use stb_image; audio uses WAV/OGG/MP3 decoders.
