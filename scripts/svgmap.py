#! /usr/bin/env python3 -B

import json
from math import log, pi, radians, tan

import click


def project(coordinate, center, zoom):
    # https://en.wikipedia.org/wiki/Web_Mercator_projection
    coordinate = (radians(coordinate[0]), radians(coordinate[1]))
    center = (radians(center[0]), radians(center[1]))
    lon, lat = coordinate
    x = (lon + pi) / (2 * pi)
    y = (pi - log(tan(pi / 4 + lat / 2))) / (2 * pi)
    clon, clat = center
    cx = (clon + pi) / (2 * pi)
    cy = (pi - log(tan(pi / 4 + clat / 2))) / (2 * pi)
    # print('c', x, y)
    x = x - cx
    y = y - cy
    # print('o', x, y)
    x = x * pow(2.0, zoom)
    y = y * pow(2.0, zoom)
    # print('s', x, y)
    x = (x + 1) * 512
    y = (y + 1) * 512
    return (x, y)


def geojson_to_svg(js, center=None, zoom=15):
    svg = '<?xml version="1.0"?>\n'
    svg += '<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024">\n'
    if center is None:
        coordinates = []
        for feature in js["features"]:
            geometry = feature["geometry"]
            if geometry["type"] == "Polygon":
                coordinates.extend(
                    point for outline in geometry["coordinates"] for point in outline
                )
            elif geometry["type"] == "LineString":
                coordinates.extend(geometry["coordinates"])
        center = (
            tuple(
                (
                    min(point[axis] for point in coordinates)
                    + max(point[axis] for point in coordinates)
                )
                / 2
                for axis in (0, 1)
            )
            if coordinates
            else (0, 0)
        )
    for feature in js["features"]:
        geometry = feature["geometry"]
        if geometry["type"] == "Polygon":
            points = ""
            for outline in geometry["coordinates"]:
                for coordinate in outline:
                    x, y = project(coordinate, center, zoom)
                    points += f"{x},{y} "
            svg += f'<polygon points="{points}" style="fill:lime;stroke:black;stroke-width:1" />\n'
        elif geometry["type"] == "LineString":
            points = ""
            for coordinate in geometry["coordinates"]:
                x, y = project(coordinate, center, zoom)
                points += f"{x},{y} "
            svg += f'<polyline points="{points}" style="fill:none;stroke:black;stroke-width:2" />\n'
        else:
            print("unsupported " + geometry["type"])
    svg += "</svg>\n"
    return svg


@click.command()
@click.argument("mapname")
@click.argument("svgname")
def run(mapname="map.json", svgname="map.svg"):
    with open(mapname) as f:
        js = json.load(f)
    if js.get("type") != "FeatureCollection" or not isinstance(
        js.get("features"), list
    ):
        raise click.BadParameter(
            "expected a GeoJSON FeatureCollection", param_hint="mapname"
        )
    svg = geojson_to_svg(js)
    with open(svgname, "w") as f:
        f.write(svg)


if __name__ == "__main__":
    run()
