import std;
import yocto;

yocto::scene_data     module_client_scene();
const yocto::frame3f* module_client_identity();

static void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

int main() {
  using namespace yocto;
  try {
    require(module_client_identity() == &identity3x4f,
        "constant identity differs between translation units");
    // Exercise exported templates with a type supplied by the importer.
    auto [lines, vertices] = subdivide_lines<float>({{0, 1}}, {0, 2});
    require(lines.size() == 2 && vertices.size() == 3,
        "subdivision template is not usable");
    auto img = make_image(
        {2, 2}, [](vec2f uv) { return vec4f{uv.x, uv.y, 0.5f, 1}; });
    require(img.size() == vec2i{2, 2}, "image template is not usable");

    auto count = 0;
    auto cli   = make_cli("smoke", "module integration test");
    add_option(cli, "count", count, "sample count");
    parse_cli(cli, std::vector<std::string>{"smoke", "--count", "3"});
    require(count == 3, "CLI template is not usable");

    auto timer  = simple_timer{};
    timer.start = 0;
    timer.stop  = 3'723'004'000'000;
    require(
        elapsed_formatted(timer) == "01:02:03.004", "timer formatting changed");

    for (auto sampler :
        {trace_sampler_type::pathtest, trace_sampler_type::lightsampling}) {
      auto params    = trace_params{};
      params.sampler = sampler;
      require(
          is_sampler_lit(params), "light-sampling renderer was not recognized");
    }

    auto scene        = module_client_scene();
    auto params       = trace_params{};
    params.resolution = 8;
    params.samples    = 1;
    params.bounces    = 2;
    params.sampler    = trace_sampler_type::eyelight;
    params.noparallel = true;
    auto bvh          = make_trace_bvh(scene, params);
    auto hit          = intersect_scene_bvh(
        bvh.bvh, scene, eval_camera(scene.cameras[0], {0.5f, 0.5f}, {0, 0}));
    require(hit.hit && hit.instance == 0,
        "scene ABI mismatch between translation units");
    auto render = trace_image(scene, params);
    require(render.size() == vec2i{8, 8}, "render size is incorrect");
    auto energy = 0.0f;
    for (auto pixel : render) {
      require(std::isfinite(pixel.x) && std::isfinite(pixel.y) &&
                  std::isfinite(pixel.z),
          "non-finite rendered pixel");
      energy += pixel.x + pixel.y + pixel.z;
    }
    require(energy > 0, "render is empty");

    // Exercise compiled I/O implementations and codec dependencies.
    save_shape("smoke.ply", scene.shapes[0]);
    auto shape = load_shape("smoke.ply");
    require(shape.positions == scene.shapes[0].positions,
        "shape I/O round trip failed");
    auto bytes = image<vec4b>{{2, 2}, vec4b{64, 128, 255, 255}};
    save_imageb("smoke.png", bytes);
    require(load_imageb("smoke.png") == bytes, "PNG I/O round trip failed");
    std::filesystem::remove("smoke.ply");
    std::filesystem::remove("smoke.png");
    std::cout << "render energy: " << energy << '\n';
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
