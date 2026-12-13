import std;
import yocto.imageio;
import yocto.cli;

static void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

int main() {
  using namespace yocto;
  try {
    auto source_pixels = std::array{1.0f, 2.0f, 3.0f, 4.0f};
    auto copied        = yocto::image<float>{{2, 2}, source_pixels};
    source_pixels[0]   = 5;
    require(copied[{0, 0}] == 1 && copied[{1, 1}] == 4,
        "image span constructor did not copy its pixels");
    auto subset = yocto::image<float>{
        {2, 1}, std::span{source_pixels}.subspan(1, 2)};
    require(subset[{0, 0}] == 2 && subset[{1, 0}] == 3,
        "image span constructor ignored the selected subspan");
    require(yocto::image<float>{{0, 0}, std::span<const float>{}}.empty(),
        "empty pixel span did not produce an empty image");
    for (auto size : {vec2i{2, 3}, vec2i{1, 1}, vec2i{-1, 0}}) {
      auto rejected = false;
      try {
        auto values = size.x < 0 ? std::span<const float>{}
                                 : std::span<const float>{source_pixels};
        (void)yocto::image<float>{size, values};
      } catch (const std::invalid_argument&) {
        rejected = true;
      }
      require(rejected, "image span constructor accepted invalid dimensions");
    }

    auto image = make_image(
        {3, 2}, [](vec2f uv) { return vec4f{uv.x, uv.y, 0.5f, 1}; });
    auto pixels   = float_to_byte(image);
    auto constant = yocto::image<vec4f>{{3, 2}, vec4f{0.25f, 0.5f, 0.75f, 1}};
    auto resized  = resize_image(constant, {9, 6});
    require(resized.size() == vec2i{9, 6}, "float resize dimensions changed");
    for (auto pixel : resized)
      require(length(pixel - constant[{0, 0}]) < 0.0001f,
          "float resize changed constant pixels");
    auto constant_bytes = float_to_byte(constant);
    auto resized_bytes  = resize_image(constant_bytes, {6, 0});
    require(resized_bytes.size() == vec2i{6, 4},
        "byte resize aspect ratio changed");
    for (auto pixel : resized_bytes)
      require(pixel == constant_bytes[{0, 0}],
          "byte resize changed constant pixels");
    auto adobe = get_color_scape_params(color_space::adobe);
    require(std::abs(adobe.curve_gamma - 563.0f / 256.0f) < 0.0001f,
        "Adobe RGB gamma was not initialized");
    auto srgb = get_color_scape_params(color_space::srgb);
    require(srgb.curve_gamma == 2.4f && srgb.curve_abcd.w > 0,
        "sRGB transfer curve was not initialized");

    auto edge_image    = yocto::image<float>{{2, 1}, 0.0f};
    edge_image[{1, 0}] = 1;
    auto edge_curve    = std::vector<float>{0, 1};
    auto kernel        = reconstruction_type::hat;
    require(reconstruct_image(edge_image, {0, 0.5f}, kernel, true) == 0,
        "image reconstruction did not clamp at the boundary");
    require(reconstruct_image(edge_image, {0, 0.5f}, kernel, false) == 0.5f,
        "image reconstruction did not wrap at the boundary");
    require(reconstruct_curve(edge_curve, 0, kernel, true) == 0 &&
                reconstruct_curve(edge_curve, 0, kernel, false) == 0.5f,
        "curve reconstruction ignored its boundary mode");
    auto constant_curve = std::vector<vec3f>(4, {1, 2, 3});
    require(
        reconstruct_curve(constant_curve, 0.5f, kernel, true) == vec3f{1, 2, 3},
        "vector curve reconstruction changed constant values");
    auto calls = 0;
    reconstruct_curve(
        edge_curve, 0.5f,
        [&](float) {
          ++calls;
          return 0.0f;
        },
        1, true);
    require(calls == 2, "curve reconstruction ignored its kernel radius");
    require(reconstruct_curve(std::vector<float>{}, 0, kernel, false) == 0,
        "empty curve reconstruction failed");

    save_imageb("component-image.png", pixels);
    require(load_imageb("component-image.png") == pixels,
        "image component round trip failed");
    save_text("component-image.txt", "standalone components");
    require(load_text("component-image.txt") == "standalone components",
        "file component round trip failed");
    auto count = 0;
    auto cli   = make_cli("image-component", "independent module client");
    add_option(cli, "count", count, "sample count");
    parse_cli(cli, std::vector<std::string>{"image-component", "--count", "3"});
    require(count == 3, "CLI component parsing failed");
    auto timer  = simple_timer{};
    timer.start = 0;
    timer.stop  = 3'723'004'000'000;
    require(elapsed_formatted(timer) == "01:02:03.004",
        "CLI component formatting failed");
    std::filesystem::remove("component-image.png");
    std::filesystem::remove("component-image.txt");
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
