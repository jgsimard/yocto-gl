import std;
import yocto.imageio;
import yocto.cli;

static void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

int main() {
  using namespace yocto;
  try {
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
