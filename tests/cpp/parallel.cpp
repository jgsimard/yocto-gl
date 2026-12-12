#include <yocto/yocto_sceneio_internal.h>

static void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

static void check_parallel_helpers(bool serial) {
  using namespace yocto::sceneio_detail;

  auto counts = std::array<std::atomic<int>, 32>{};
  parallel_for(counts.size(), serial,
      [&](std::size_t index) { counts[index].fetch_add(1); });
  for (auto& count : counts) {
    require(count == 1, "parallel_for must visit each element exactly once");
  }

  const auto inputs  = std::vector<int>{1, 2, 3, 4};
  auto       outputs = std::vector<int>(inputs.size());
  parallel_zip(inputs, outputs, serial,
      [](int input, int& output) { output = input * 2; });
  require(outputs == std::vector<int>{2, 4, 6, 8},
      "parallel_zip lost element pairing or mutable references");

  auto empty = std::vector<int>{};
  parallel_zip(empty, empty, serial, [](int&, int&) {
    throw std::runtime_error("empty sequences must not invoke the callback");
  });

  auto mismatched = false;
  try {
    parallel_zip(inputs, empty, serial, [](int, int&) {});
  } catch (const std::out_of_range&) {
    mismatched = true;
  }
  require(mismatched, "parallel_zip must reject mismatched lengths");

  auto standard_error = false;
  try {
    parallel_zip(inputs, outputs, serial,
        [](int, int&) { throw std::runtime_error("callback failure"); });
  } catch (const std::runtime_error& error) {
    standard_error = std::string{error.what()} == "callback failure";
  }
  require(standard_error, "parallel_zip lost the callback exception");

  auto custom_error = false;
  try {
    parallel_zip(inputs, outputs, serial, [](int, int&) { throw 42; });
  } catch (int error) {
    custom_error = error == 42;
  }
  require(custom_error, "parallel_zip lost a non-standard callback exception");
}

int main() {
  try {
    check_parallel_helpers(true);
    check_parallel_helpers(false);
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
