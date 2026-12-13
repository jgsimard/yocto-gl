import std;
import yocto.sceneio;
import yocto.modelio;

static void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

int main() {
  using namespace yocto;
  try {
    auto directory = std::filesystem::path{"sceneio-test-data"};
    std::filesystem::create_directories(directory);

    // Force the text parsers through fast_float rather than binary I/O.
    auto numeric_fixtures = std::vector<std::pair<std::string, std::string>>{
        {"obj", R"(v -1.25e+1 .5 -0
v 1.25e+1 -5e-1 1e-3
v 0 1E+0 -2.5E-2
f 1 2 3
)"},
        {"ply", R"(ply
format ascii 1.0
element vertex 3
property float x
property float y
property float z
element face 1
property list uchar int vertex_indices
end_header
-1.25e+1 .5 -0
1.25e+1 -5e-1 1e-3
0 1E+0 -2.5E-2
3 0 1 2
)"},
        {"stl", R"(solid numeric
facet normal 0 0 1
outer loop
vertex -1.25e+1 .5 -0
vertex 1.25e+1 -5e-1 1e-3
vertex 0 1E+0 -2.5E-2
endloop
endfacet
endsolid numeric
)"}};
    for (const auto& [extension, text] : numeric_fixtures) {
      auto filename = (directory / ("numeric." + extension)).string();
      save_text(filename, text);
      auto shape = load_shape(filename);
      require(shape.positions == std::vector<vec3f>{{-12.5f, 0.5f, -0.0f},
                                     {12.5f, -0.5f, 0.001f}, {0, 1, -0.025f}},
          "text float parsing changed");
      require(std::signbit(shape.positions[0].z), "negative zero was lost");
      require(shape.triangles == std::vector<vec3i>{{0, 1, 2}},
          "text mesh connectivity changed");
    }

    auto malformed_stl      = (directory / "malformed.stl").string();
    auto malformed_stl_text = numeric_fixtures.back().second;
    malformed_stl_text.replace(malformed_stl_text.find("outer loop"),
        std::string{"outer loop"}.size(), "outer invalid");
    save_text(malformed_stl, malformed_stl_text);
    auto malformed_stl_failed = false;
    try {
      (void)load_shape(malformed_stl);
    } catch (const std::runtime_error&) {
      malformed_stl_failed = true;
    }
    require(malformed_stl_failed, "invalid STL loop syntax was accepted");

    // Exercise every PLY encoding through the split model I/O implementation.
    // More vertices than properties catches incorrect per-property counters.
    auto ply_positions = std::vector<std::array<float, 3>>{
        {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {0.5f, 0.5f, 1}};
    auto ply_triangles = std::vector<std::array<int, 3>>{
        {0, 1, 4}, {1, 3, 4}, {3, 2, 4}, {2, 0, 4}};
    auto confidence = std::vector<double>{0.25, 0.5, 1, 2, 4};
    for (auto format : {ply_format::ascii, ply_format::binary_little_endian,
             ply_format::binary_big_endian}) {
      auto ply   = ply_model{};
      ply.format = format;
      require(add_positions(ply, ply_positions), "cannot add PLY positions");
      require(add_triangles(ply, ply_triangles), "cannot add PLY triangles");
      require(add_value(ply, "vertex", "confidence", confidence),
          "cannot add PLY double property");
      auto filename =
          (directory / ("encoding-" + std::to_string((int)format) + ".ply"))
              .string();
      auto error = std::string{};
      require(save_ply(filename, ply, error), "PLY encoding save failed");
      auto loaded = ply_model{};
      require(load_ply(filename, loaded, error), "PLY encoding load failed");
      auto positions = std::vector<std::array<float, 3>>{};
      auto triangles = std::vector<std::array<int, 3>>{};
      auto values    = std::vector<double>{};
      require(get_positions(loaded, positions) && positions == ply_positions,
          "PLY encoding changed positions");
      require(get_triangles(loaded, triangles) && triangles == ply_triangles,
          "PLY encoding changed triangles");
      require(get_value(loaded, "vertex", "confidence", values) &&
                  values == confidence,
          "PLY encoding changed double properties");
    }

    for (auto ascii : {false, true}) {
      auto stl = stl_model{};
      add_triangles(stl, ply_triangles, ply_positions, {});
      auto filename =
          (directory / (ascii ? "mesh-ascii.stl" : "mesh-binary.stl")).string();
      auto error = std::string{};
      require(
          save_stl(filename, stl, error, ascii), "STL encoding save failed");
      for (auto unique : {false, true}) {
        auto loaded = stl_model{};
        require(load_stl(filename, loaded, error, unique),
            "STL encoding load failed");
        require(loaded.shapes.size() == 1, "STL shape count changed");
        const auto& shape = loaded.shapes.front();
        require(shape.positions.size() ==
                    (unique ? ply_positions.size() : ply_triangles.size() * 3),
            "STL vertex deduplication changed");
        require(shape.triangles.size() == ply_triangles.size(),
            "STL triangle count changed");
        for (auto index = std::size_t{0}; index < ply_triangles.size();
            index++) {
          for (auto corner = 0; corner < 3; corner++) {
            require(
                shape.positions[(
                    std::size_t)shape.triangles[index][(std::size_t)corner]] ==
                    ply_positions[(
                        std::size_t)ply_triangles[index][(std::size_t)corner]],
                "STL vertex deduplication changed geometry");
          }
        }
      }
    }

    auto scene = scene_data{};
    scene.cameras.emplace_back();
    scene.cameras.back().frame.o = {0, 0, 2};
    scene.camera_names.push_back("camera");
    scene.shapes.push_back(make_rect());
    scene.shapes.back().triangles = quads_to_triangles(
        scene.shapes.back().quads);
    scene.shapes.back().quads.clear();
    scene.shape_names.push_back("rectangle");
    scene.materials.emplace_back();
    scene.materials.back().color = {0.8f, 0.5f, 0.2f};
    scene.material_names.push_back("matte");
    scene.instances.push_back({identity3x4f, 0, 0});
    scene.instance_names.push_back("instance");

    // These entry points now live in different implementation units. Test
    // scene dispatch, referenced data files and the cross-file helper calls.
    for (auto extension : {"json", "obj", "ply", "stl", "gltf"}) {
      auto filename =
          (directory / (std::string{"scene."} + extension)).string();
      make_scene_directories(filename, scene);
      save_scene(filename, scene, true);
      auto loaded = load_scene(filename, true);
      require(!loaded.cameras.empty(), "scene camera was lost");
      require(!loaded.instances.empty(), "scene instances were lost");
      require(!loaded.shapes.empty(), "scene geometry was lost");
      auto count = std::size_t{0};
      for (const auto& shape : loaded.shapes) count += shape.positions.size();
      require(count >= scene.shapes.front().positions.size(),
          "scene vertices were lost");
      auto before = compute_bounds(scene);
      auto after  = compute_bounds(loaded);
      require(length(before.min - after.min) < 0.0001f &&
                  length(before.max - after.max) < 0.0001f,
          "scene geometry bounds changed");
      for (const auto& shape : loaded.shapes) {
        for (auto position : shape.positions) {
          require(std::isfinite(position.x) && std::isfinite(position.y) &&
                      std::isfinite(position.z),
              "invalid loaded position");
        }
      }
      if (std::string{extension} == "json") {
        require(loaded.materials.front().color == scene.materials.front().color,
            "JSON material conversion changed");
      }
    }

    // Exercise cgltf's sampler enums and referenced PNG textures together.
    auto textured = scene;
    textured.shapes.front().colors.assign(
        textured.shapes.front().positions.size(), {0.25f, 0.5f, 0.75f, 1});
    textured.shapes.front().radius.assign(
        textured.shapes.front().positions.size(), 0.1f);
    textured.textures.emplace_back();
    textured.textures.back().pixelsb = image<vec4b>{
        {2, 2}, vec4b{64, 128, 192, 255}};
    textured.texture_names.push_back("constant");
    textured.materials.front().type      = material_type::gltfpbr;
    textured.materials.front().color_tex = 0;
    auto textured_name = (directory / "textured.gltf").string();
    make_scene_directories(textured_name, textured);
    save_scene(textured_name, textured, true);
    auto        textured_loaded = load_scene(textured_name, true);
    const auto& before_shape    = textured.shapes.front();
    const auto& after_shape     = textured_loaded.shapes.front();
    require(after_shape.positions == before_shape.positions &&
                after_shape.normals == before_shape.normals &&
                after_shape.texcoords == before_shape.texcoords &&
                after_shape.colors == before_shape.colors &&
                after_shape.radius == before_shape.radius,
        "glTF span attributes changed during round trip");
    auto textured_material = textured_loaded.instances.at(0).material;
    auto color_texture =
        textured_loaded.materials.at((std::size_t)textured_material).color_tex;
    require(
        color_texture >= 0 &&
            textured_loaded.textures.at((std::size_t)color_texture).pixelsb ==
                textured.textures.front().pixelsb,
        "textured glTF round trip changed");

    // Exercise PBRT import independently of the existing exporter's partial
    // geometry conversion. It is not a lossless round-trip format here.
    auto pbrt = (directory / "fixture.pbrt").string();
    save_text(
        pbrt, R"(Film "image" "integer xresolution" 8 "integer yresolution" 8
LookAt 0 0 2 0 0 0 0 1 0
Camera "perspective" "float fov" 45
WorldBegin
MakeNamedMaterial "matte" "string type" "matte" "rgb Kd" [8e-1 .5 2E-1]
NamedMaterial "matte"
Shape "trianglemesh" "integer indices" [0 1 2] "point P" [-1e+0 -1E0 -0 1e0 -1e0 0 0 1E+0 0]
WorldEnd
)");
    auto imported = load_scene(pbrt, true);
    require(imported.shapes.size() == 1 &&
                imported.shapes[0].positions.size() == 3 &&
                imported.shapes[0].triangles.size() == 1,
        "PBRT import changed");
    require(imported.materials[(std::size_t)imported.instances.front().material]
                        .color == vec3f{0.8f, 0.5f, 0.2f} &&
                imported.shapes.front().positions.front() == vec3f{-1, -1, 0},
        "PBRT scientific notation changed");
    auto exported = (directory / "export.pbrt").string();
    save_scene(exported, scene, true);
    require(load_text(exported).find("WorldEnd") != std::string::npos,
        "PBRT scene export failed");

    // Preserve JSON string ownership, numeric conversions and duplicate keys.
    auto json_edges = (directory / "json-edges.json").string();
    for (auto text : {R"({})", R"({"asset":{"version":"4.0"}})",
             R"({"asset":{"version":"4.1"}})"}) {
      save_text(json_edges, text);
      auto failed = false;
      try {
        (void)load_scene(json_edges, true);
      } catch (const io_error&) {
        failed = true;
      }
      require(failed, "unsupported JSON scene version was accepted");
    }
    save_text(json_edges, std::string{"\xef\xbb\xbf"} + R"({
      "asset":{"version":"5.0","copyright":"quoted \" slash \\ \u00e9\u0000tail"},
      "cameras":[{"name":"cam\u00e9ra","orthographic":true,
        "lens":0.02,"lens":0.04,"focus":1e2,
        "frame":[1,0,0,0,1,0,0,0,1,1,2,3,999]}],
      "materials":[{"name":"mat\u00e9riel","type":"unknown",
        "color":[1,1,1],"color":[0.125,-0.0,0.75]},
        {"name":"numeric-enum","type":17}]
    })");
    auto edge_scene = load_scene(json_edges, true);
    auto copyright = std::string{"quoted \" slash \\ \xc3\xa9"} + '\0' + "tail";
    require(edge_scene.copyright == copyright &&
                edge_scene.camera_names.front() == "cam\xc3\xa9ra" &&
                edge_scene.material_names.front() == "mat\xc3\xa9riel",
        "JSON escaped strings changed");
    require(edge_scene.cameras.front().orthographic &&
                edge_scene.cameras.front().lens == 0.04f &&
                edge_scene.cameras.front().focus == 100 &&
                edge_scene.cameras.front().frame.o == vec3f{1, 2, 3},
        "JSON duplicate keys or numeric conversions changed");
    require(
        edge_scene.materials.front().type == material_type::matte &&
            edge_scene.materials.back().type == material_type::matte &&
            edge_scene.materials.front().color == vec3f{0.125f, -0.0f, 0.75f} &&
            std::signbit(edge_scene.materials.front().color.y),
        "JSON enum fallback or negative zero changed");
    auto json_roundtrip = (directory / "json-edges-roundtrip.json").string();
    save_scene(json_roundtrip, edge_scene, true);
    auto edge_loaded = load_scene(json_roundtrip, true);
    require(edge_loaded.copyright == copyright &&
                edge_loaded.camera_names == edge_scene.camera_names &&
                edge_loaded.material_names == edge_scene.material_names &&
                std::signbit(edge_loaded.materials.front().color.y),
        "JSON writer lost escaped strings or negative zero");
    edge_scene.materials.front().ior = std::numeric_limits<float>::infinity();
    save_scene(json_roundtrip, edge_scene, true);
    require(load_text(json_roundtrip).find("null") != std::string::npos,
        "non-finite JSON numbers were not written as null");

    for (auto field :
        {R"("lens":"invalid")", R"("orthographic":1)", R"("frame":[1,2,3])"}) {
      save_text(json_edges,
          std::string{R"({"asset":{"version":"5.0"},"cameras":[{)"} + field +
              "}]}");
      auto failed = false;
      try {
        (void)load_scene(json_edges, true);
      } catch (const io_error&) {
        failed = true;
      }
      require(failed, "invalid JSON field type was accepted");
    }

    auto xml = (directory / "scene.xml").string();
    save_scene(xml, scene, true);
    require(load_text(xml).find("<scene") != std::string::npos,
        "Mitsuba scene export failed");

    // Image encoders share buffer handling but retain their format arguments.
    auto bytes     = image<vec4b>{{3, 2}};
    bytes.pixels() = {{0, 32, 64, 255}, {96, 128, 160, 255},
        {192, 224, 255, 255}, {255, 128, 0, 255}, {32, 96, 192, 255},
        {160, 64, 224, 255}};
    for (auto extension : {"png", "bmp", "tga"}) {
      auto filename =
          (directory / (std::string{"image."} + extension)).string();
      save_imageb(filename, bytes);
      require(load_imageb(filename) == bytes, "byte image pixels changed");
      require(load_image(filename) == byte_to_float(bytes),
          "byte image conversion changed");
    }
    // Width >= 8 uses stb's normal RLE HDR path. The bundled decoder's
    // flat HDR path has a pre-existing GCC 15 Release issue.
    auto floats = image<vec4f>{{9, 2}, vec4f{0.25f, 0.5f, 0.75f, 1}};
    for (auto extension : {"hdr", "png", "jpg", "jpeg", "exr"}) {
      auto filename =
          (directory / (std::string{"float-image."} + extension)).string();
      save_image(filename, floats);
      auto loaded = load_image(filename);
      require(loaded.size() == floats.size(), "float image dimensions changed");
      for (auto pixel : loaded) {
        require(length(pixel - floats[{0, 0}]) < 0.02f,
            "float image pixels changed");
      }
      auto loadedb = load_imageb(filename);
      require(
          loadedb == float_to_byte(loaded), "float image conversion changed");
    }
    auto exr      = image<vec4f>{{17, 17}, vec4f{1.5f, -0.25f, 0.125f, 0.5f}};
    exr[{16, 16}] = {4, 2, 1, 0.25f};
    auto exr_filename = (directory / "compressed-image.exr").string();
    save_image(exr_filename, exr);
    require(load_image(exr_filename) == exr,
        "compressed EXR channels or HDR pixels changed");
    for (auto extension : {"png", "hdr", "exr"}) {
      auto filename =
          (directory / (std::string{"invalid."} + extension)).string();
      save_text(filename, "invalid image");
      auto failed = false;
      try {
        (void)load_image(filename);
      } catch (const io_error&) {
        failed = true;
      }
      require(failed, "invalid image did not produce an I/O error");
    }

    auto malformed = (directory / "malformed.json").string();
    save_text(malformed, "{invalid");
    auto failed = false;
    try {
      (void)load_scene(malformed, true);
    } catch (const io_error&) {
      failed = true;
    }
    require(failed, "malformed JSON did not produce an I/O error");
    std::filesystem::remove_all(directory);
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
