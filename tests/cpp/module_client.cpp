// Share imported types and inline constants across translation units.

import std;
import yocto.scene;

const yocto::frame3f* module_client_identity() {
  return &yocto::identity3x4f;
}

yocto::scene_data module_client_scene() {
  auto scene = yocto::scene_data{};
  scene.cameras.emplace_back();
  scene.cameras.back().frame.o = {0, 0, 2};
  scene.cameras.back().aspect = 1;
  scene.shapes.push_back(yocto::make_rect());
  scene.materials.emplace_back();
  scene.materials.back().color = {0.8f, 0.5f, 0.2f};
  scene.instances.push_back({yocto::identity3x4f, 0, 0});
  return scene;
}
