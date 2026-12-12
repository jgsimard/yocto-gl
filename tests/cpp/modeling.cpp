// Exercise modeling declarations and templates across the module boundary.
import std;
import yocto.modeling;

static void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

int main() {
  try {
    using namespace yocto;
    auto triangles = std::vector<vec3i>{{0, 1, 2}, {0, 2, 3}};
    auto positions = std::vector<vec3f>{
        {0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
    auto edges = triangles_edges(triangles);
    require(edges.size() == 5 && search_edge(edges, {2, 0}) >= 0,
        "modeling edge extraction changed");
    auto [all_edges, boundary] = triangles_edges_boundaries(triangles);
    require(all_edges == edges && boundary.size() == 4,
        "modeling boundary extraction changed");
    require(
        get_boundary_vertices(3, {{0, 1}, {1, 2}}) == std::vector<int>{0, 2},
        "line boundary extraction changed");
    auto [subdivided, vertices] = subdivide_triangles(triangles, positions);
    require(subdivided.size() == 8 && vertices.size() == 9,
        "subdivision template cannot call modeling implementation");

    auto grid      = make_hash_grid(positions, 0.5f);
    auto neighbors = std::vector<int>{};
    find_neighbors(grid, neighbors, vec3f{0, 0, 0}, 0.25f);
    require(neighbors == std::vector<int>{0}, "point neighbor search changed");
    find_neighbors(grid, neighbors, 0, 1.01f);
    std::sort(neighbors.begin(), neighbors.end());
    require(neighbors == std::vector<int>{1, 3},
        "neighbor search no longer skips self");

    auto normals      = std::vector<vec3f>(positions.size(), {0, 0, 1});
    auto texcoords    = std::vector<vec2f>(positions.size(), {0.5f, 0.5f});
    auto displacement = image<float>{{1, 1}, 0.75f};
    auto displaced    = displace_vertices(
        positions, normals, texcoords, displacement, 2, 0.25f);
    require(displaced[0] == vec3f{0, 0, 1}, "float displacement changed");
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
