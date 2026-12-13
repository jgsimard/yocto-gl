//
// Implementation for Yocto/Modeling.
//

//
// LICENSE:
//
// Copyright (c) 2024 -- 2024 Fabio Pellacini
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

import std.compat;
import yocto.modeling;

namespace yocto {

// Check if it is a boundary vertex
vector<int> get_boundary_vertices(int npoints, const vector<vec2i>& lines) {
  // count edge degrees
  auto degree = vector<int>((std::size_t)npoints, 0);
  for (auto& [i, j] : lines) {
    degree[(std::size_t)i] += 1;
    degree[(std::size_t)j] += 1;
  }

  // find boundary vertices
  auto boundary = vector<int>{};
  for (auto index : range(npoints)) {
    if (degree[(std::size_t)index] <= 1) boundary.push_back(index);
  }

  // done
  return boundary;
}

int search_edge(const vector<vec2i>& edges, vec2i edge_) {
  auto edge = make_edge(edge_);
  auto pos  = std::lower_bound(edges.begin(), edges.end(), edge, compare_edges);
  if (pos == edges.end() || *pos != edge) return -1;
  return (int)(pos - edges.begin());
}

// Get edges of meshes
vector<vec2i> triangles_edges(const vector<vec3i>& triangles) {
  return faces_edges(triangles, {});
}

vector<vec2i> quads_edges(const vector<vec4i>& quads) {
  return faces_edges({}, quads);
}

vector<vec2i> faces_edges(
    const vector<vec3i>& triangles, const vector<vec4i>& quads) {
  // allocate edges
  auto edges = vector<vec2i>();
  edges.reserve(triangles.size() * 3 + quads.size() * 4);

  // add edges
  for (auto& triangle : triangles) {
    edges.push_back(make_edge(triangle.x, triangle.y));
    edges.push_back(make_edge(triangle.y, triangle.z));
    edges.push_back(make_edge(triangle.z, triangle.x));
  }
  for (auto& quad : quads) {
    edges.push_back(make_edge(quad.x, quad.y));
    edges.push_back(make_edge(quad.y, quad.z));
    edges.push_back(make_edge(quad.z, quad.w));
    edges.push_back(make_edge(quad.w, quad.x));
  }

  // remove degenerates
  std::erase_if(edges, [](vec2i edge) { return edge.x == edge.y; });

  // sort edges
  std::sort(edges.begin(), edges.end(), compare_edges);

  // remove duplicates
  edges.erase(std::unique(edges.begin(), edges.end()), edges.end());

  // done
  return edges;
}

// Get edges and boundaries of meshes
vector<vec2i> triangles_boundaries(const vector<vec3i>& triangles) {
  return faces_boundaries(triangles, {});
}

vector<vec2i> quads_boundaries(const vector<vec4i>& quads) {
  return faces_boundaries({}, quads);
}

vector<vec2i> faces_boundaries(
    const vector<vec3i>& triangles, const vector<vec4i>& quads) {
  // allocate edges
  auto edges = vector<vec2i>();
  edges.reserve(triangles.size() * 3 + quads.size() * 4);

  // add edges
  for (auto& triangle : triangles) {
    edges.push_back(make_edge(triangle.x, triangle.y));
    edges.push_back(make_edge(triangle.y, triangle.z));
    edges.push_back(make_edge(triangle.z, triangle.x));
  }
  for (auto& quad : quads) {
    edges.push_back(make_edge(quad.x, quad.y));
    edges.push_back(make_edge(quad.y, quad.z));
    edges.push_back(make_edge(quad.z, quad.w));
    edges.push_back(make_edge(quad.w, quad.x));
  }

  // remove degenerates
  std::erase_if(edges, [](vec2i edge) { return edge.x == edge.y; });

  // sort edges
  std::sort(edges.begin(), edges.end(), compare_edges);

  // construct boundaries
  auto boundaries = vector<vec2i>{};
  for (auto index : range(edges.size())) {
    auto cur  = edges[index];
    auto prev = index == 0 ? vec2i{-1, -1} : edges[index - 1];
    auto next = index == edges.size() - 1 ? vec2i{-1, -1} : edges[index + 1];
    if (cur != next && cur != prev) boundaries.push_back(cur);
  }

  // done
  return boundaries;
}

// Get edges and boundaries of meshes
pair<vector<vec2i>, vector<vec2i>> triangles_edges_boundaries(
    const vector<vec3i>& triangles) {
  return faces_edges_boundaries(triangles, {});
}

pair<vector<vec2i>, vector<vec2i>> quads_edges_boundaries(
    const vector<vec4i>& quads) {
  return faces_edges_boundaries({}, quads);
}

pair<vector<vec2i>, vector<vec2i>> faces_edges_boundaries(
    const vector<vec3i>& triangles, const vector<vec4i>& quads) {
  // allocate edges
  auto edges = vector<vec2i>();
  edges.reserve(triangles.size() * 3 + quads.size() * 4);

  // add edges
  for (auto& triangle : triangles) {
    edges.push_back(make_edge(triangle.x, triangle.y));
    edges.push_back(make_edge(triangle.y, triangle.z));
    edges.push_back(make_edge(triangle.z, triangle.x));
  }
  for (auto& quad : quads) {
    edges.push_back(make_edge(quad.x, quad.y));
    edges.push_back(make_edge(quad.y, quad.z));
    edges.push_back(make_edge(quad.z, quad.w));
    edges.push_back(make_edge(quad.w, quad.x));
  }

  // remove degenerates
  std::erase_if(edges, [](vec2i edge) { return edge.x == edge.y; });

  // sort edges
  std::sort(edges.begin(), edges.end(), compare_edges);

  // construct boundaries
  auto boundaries = vector<vec2i>{};
  for (auto index : range(edges.size())) {
    auto cur  = edges[index];
    auto prev = index == 0 ? vec2i{-1, -1} : edges[index - 1];
    auto next = index == edges.size() - 1 ? vec2i{-1, -1} : edges[index + 1];
    if (cur != next && cur != prev) boundaries.push_back(cur);
  }

  // remove duplicates
  edges.erase(std::unique(edges.begin(), edges.end()), edges.end());

  // done
  return {edges, boundaries};
}

// Build adjacencies between faces (sorted counter-clockwise)
vector<vec3i> face_adjacencies(const vector<vec3i>& triangles) {
  struct face_edge {
    vec2i edge;
    int   face;
    int   edge_index;
  };
  auto get_edge = [](vec3i triangle, int i) -> vec2i {
    auto x = triangle[i], y = triangle[i < 2 ? i + 1 : 0];
    return x < y ? vec2i{x, y} : vec2i{y, x};
  };
  auto edges = vector<face_edge>{};
  edges.reserve(triangles.size() * 3);
  for (auto tid : range((int)triangles.size())) {
    for (auto k = 0; k < 3; ++k) {
      auto edge = get_edge(triangles[(std::size_t)tid], k);
      edges.push_back({edge, tid, k});
    }
  }
  sort(edges.begin(), edges.end(), [](auto a_, auto b_) {
    auto a = a_.edge, b = b_.edge;
    return a.x < b.x || (a.x == b.x && a.y < b.y);
  });

  auto adjacencies = vector<vec3i>{triangles.size(), vec3i{-1, -1, -1}};
  for (auto eid : range((int)edges.size() - 1)) {
    if (edges[(std::size_t)eid].edge == edges[(std::size_t)(eid + 1)].edge)
      continue;
    adjacencies[(std::size_t)edges[(std::size_t)eid].face]
               [edges[(std::size_t)eid].edge_index] =
                   edges[(std::size_t)(eid + 1)].face;
    adjacencies[(std::size_t)edges[(std::size_t)(eid + 1)].face]
               [edges[(std::size_t)(eid + 1)].edge_index] =
                   edges[(std::size_t)eid].face;
  }

  return adjacencies;
}

// Build adjacencies between vertices (sorted counter-clockwise)
vector<vector<int>> vertex_adjacencies(
    const vector<vec3i>& triangles, const vector<vec3i>& adjacencies) {
  auto find_index = [](vec3i v, int x) {
    if (v.x == x) return 0;
    if (v.y == x) return 1;
    if (v.z == x) return 2;
    return -1;
  };

  // For each vertex, find any adjacent face.
  auto num_vertices     = 0;
  auto face_from_vertex = vector<int>(triangles.size() * 3, -1);

  for (auto i = 0; i < (int)triangles.size(); ++i) {
    for (auto k : range(3)) {
      face_from_vertex[(std::size_t)triangles[(std::size_t)i][k]] = i;
      num_vertices = max(num_vertices, triangles[(std::size_t)i][k]);
    }
  }

  // Init result.
  auto result = vector<vector<int>>((std::size_t)num_vertices);

  // For each vertex, loop around it and build its adjacency.
  for (auto i = 0; i < num_vertices; ++i) {
    result[(std::size_t)i].reserve(6);
    auto first_face = face_from_vertex[(std::size_t)i];
    if (first_face == -1) continue;

    auto face = first_face;
    while (true) {
      auto k = find_index(triangles[(std::size_t)face], i);
      k      = k != 0 ? k - 1 : 2;
      result[(std::size_t)i].push_back(triangles[(std::size_t)face][k]);
      face = adjacencies[(std::size_t)face][k];
      if (face == -1) break;
      if (face == first_face) break;
    }
  }

  return result;
}

// Build adjacencies between each vertex and its adjacent faces.
// Adjacencies are sorted counter-clockwise and have same starting points as
// vertex_adjacencies()
vector<vector<int>> vertex_to_faces_adjacencies(
    const vector<vec3i>& triangles, const vector<vec3i>& adjacencies) {
  auto find_index = [](vec3i v, int x) {
    if (v.x == x) return 0;
    if (v.y == x) return 1;
    if (v.z == x) return 2;
    return -1;
  };

  // For each vertex, find any adjacent face.
  auto num_vertices     = 0;
  auto face_from_vertex = vector<int>(triangles.size() * 3, -1);

  for (auto i = 0; i < (int)triangles.size(); ++i) {
    for (auto k : range(3)) {
      face_from_vertex[(std::size_t)triangles[(std::size_t)i][k]] = i;
      num_vertices = max(num_vertices, triangles[(std::size_t)i][k]);
    }
  }

  // Init result.
  auto result = vector<vector<int>>((std::size_t)num_vertices);

  // For each vertex, loop around it and build its adjacency.
  for (auto i = 0; i < num_vertices; ++i) {
    result[(std::size_t)i].reserve(6);
    auto first_face = face_from_vertex[(std::size_t)i];
    if (first_face == -1) continue;

    auto face = first_face;
    while (true) {
      auto k = find_index(triangles[(std::size_t)face], i);
      k      = k != 0 ? k - 1 : 2;
      face   = adjacencies[(std::size_t)face][k];
      result[(std::size_t)i].push_back(face);
      if (face == -1) break;
      if (face == first_face) break;
    }
  }

  return result;
}

// Compute boundaries as a list of loops (sorted counter-clockwise)
vector<vector<int>> ordered_boundaries(const vector<vec3i>& triangles,
    const vector<vec3i>& adjacency, int num_vertices) {
  // map every boundary vertex to its next one
  auto next_vert = vector<int>((std::size_t)num_vertices, -1);
  for (auto i = 0; i < (int)triangles.size(); ++i) {
    for (auto k = 0; k < 3; ++k) {
      if (adjacency[(std::size_t)i][k] == -1)
        next_vert[(std::size_t)triangles[(std::size_t)i][k]] =
            triangles[(std::size_t)i][(k + 1) % 3];
    }
  }

  // result
  auto boundaries = vector<vector<int>>();

  // arrange boundary vertices in loops
  for (auto i : range(next_vert.size())) {
    if (next_vert[i] == -1) continue;

    // add new empty boundary
    boundaries.emplace_back();
    auto current = (int)i;

    while (true) {
      auto next = next_vert[(std::size_t)current];
      if (next == -1) {
        return {};
      }
      next_vert[(std::size_t)current] = -1;
      boundaries.back().push_back(current);

      // close loop if necessary
      if ((std::size_t)next == i)
        break;
      else
        current = next;
    }
  }

  return boundaries;
}

// Displace vertices
vector<vec3f> displace_vertices(const vector<vec3f>& positions,
    const vector<vec3f>& normals, const vector<vec2f>& texcoords,
    const image<float>& displacement, float scale, float offset) {
  if (texcoords.empty()) return positions;
  auto displaced = positions;
  for (auto idx : range(displaced.size())) {
    displaced[idx] += normals[idx] *
                      (eval_image(displacement, texcoords[idx]) - offset) *
                      scale;
  }
  return displaced;
}

vector<vec3f> displace_vertices(const vector<vec3f>& positions,
    const vector<vec3f>& normals, const vector<vec2f>& texcoords,
    const image<vec4f>& displacement, float scale, float offset) {
  if (texcoords.empty()) return positions;
  auto displaced = positions;
  for (auto idx : range(displaced.size())) {
    displaced[idx] +=
        normals[idx] *
        (mean(xyz(eval_image(displacement, texcoords[idx]))) - offset) * scale;
  }
  return displaced;
}

// Displacement
shape_data displace_shape(const shape_data& shape,
    const image<float>& displacement, float height, float offset) {
  if (displacement.empty() || shape.texcoords.empty() ||
      shape.normals.empty() || (shape.triangles.empty() && shape.quads.empty()))
    return shape;
  auto displaced      = shape;
  displaced.positions = displace_vertices(displaced.positions,
      displaced.normals, displaced.texcoords, displacement, height, offset);
  displaced.normals   = compute_normals(displaced);
  return displaced;
}

shape_data displace_shape(const shape_data& shape,
    const image<vec4f>& displacement, float height, float offset) {
  if (displacement.empty() || shape.texcoords.empty() ||
      shape.normals.empty() || (shape.triangles.empty() && shape.quads.empty()))
    return shape;
  auto displaced      = shape;
  displaced.positions = displace_vertices(displaced.positions,
      displaced.normals, displaced.texcoords, displacement, height, offset);
  displaced.normals   = compute_normals(displaced);
  return displaced;
}

// Create a hash_grid
hash_grid make_hash_grid(float cell_size) {
  auto grid          = hash_grid{};
  grid.cell_size     = cell_size;
  grid.cell_inv_size = 1 / cell_size;
  return grid;
}

hash_grid make_hash_grid(const vector<vec3f>& positions, float cell_size) {
  auto grid          = hash_grid{};
  grid.cell_size     = cell_size;
  grid.cell_inv_size = 1 / cell_size;
  for (auto& position : positions) insert_vertex(grid, position);
  return grid;
}

// Inserts a point into the grid
int insert_vertex(hash_grid& grid, vec3f position) {
  auto vertex_id = (int)grid.positions.size();
  auto cell      = get_cell_index(grid, position);
  grid.cells[cell].push_back(vertex_id);
  grid.positions.push_back(position);
  return vertex_id;
}

// Finds the nearest neighbors within a given radius
void find_neighbors(const hash_grid& grid, vector<int>& neighbors,
    vec3f position, float max_radius, int skip_id) {
  auto cell        = get_cell_index(grid, position);
  auto cell_radius = (int)(max_radius * grid.cell_inv_size) + 1;
  neighbors.clear();
  auto max_radius_squared = max_radius * max_radius;
  for (auto k = -cell_radius; k <= cell_radius; k++) {
    for (auto j = -cell_radius; j <= cell_radius; j++) {
      for (auto i = -cell_radius; i <= cell_radius; i++) {
        auto ncell         = cell + vec3i{i, j, k};
        auto cell_iterator = grid.cells.find(ncell);
        if (cell_iterator == grid.cells.end()) continue;
        auto& ncell_vertices = cell_iterator->second;
        for (auto vertex_id : ncell_vertices) {
          if (distance_squared(grid.positions[(std::size_t)vertex_id],
                  position) > max_radius_squared)
            continue;
          if (vertex_id == skip_id) continue;
          neighbors.push_back(vertex_id);
        }
      }
    }
  }
}

void find_neighbors(const hash_grid& grid, vector<int>& neighbors,
    vec3f position, float max_radius) {
  find_neighbors(grid, neighbors, position, max_radius, -1);
}

void find_neighbors(const hash_grid& grid, vector<int>& neighbors, int vertex,
    float max_radius) {
  find_neighbors(
      grid, neighbors, grid.positions[(std::size_t)vertex], max_radius, vertex);
}

}  // namespace yocto
