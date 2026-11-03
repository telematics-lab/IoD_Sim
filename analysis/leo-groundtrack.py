#!/usr/bin/env python3
"""Ground tracks of a LEO constellation against the scenario's area of interest.

Draws, on an equirectangular world map, the sub-satellite track of every satellite
of a run, marks where each one starts, and overlays the scenario `origin`. Below it,
the best elevation angle the constellation offers over that origin as the run
progresses.

Usage:
    leo-groundtrack.py [results_dir] [--origin LAT,LON]

With no results_dir the script lists the runs under ../results and asks which one
to open. Positions come from `leo-sat-trace.csv`; the origin and the orbital
shells are read back from the `config.json` the run saved next to it.
"""

import argparse
import math
import os
import sys

try:
    import jstyleson
    import numpy as np
    import pandas as pd

    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    from matplotlib.collections import PolyCollection
    from matplotlib.lines import Line2D
except ImportError as exc:
    # The analysis dependencies live in the .venv tools/configure-iodsim.sh creates.
    # Say how to get into it instead of leaving the user with a bare traceback.
    repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    venv = os.path.join(repo, '.venv')
    if sys.prefix != sys.base_prefix:
        hint = (f'The active virtual environment ({sys.prefix}) lacks it; install the '
                f'analysis requirements with:\n'
                f'    pip install -r {os.path.join(repo, "analysis", "requirements.txt")}')
    elif os.path.isdir(venv):
        hint = ('No virtual environment is active. Activate the IoD_Sim one with:\n'
                f'    source {os.path.join(venv, "bin", "activate")}')
    else:
        hint = ('No virtual environment found. Create it with:\n'
                f'    {os.path.join(repo, "tools", "configure-iodsim.sh")}')
    sys.exit(f'WARNING: missing Python module {exc.name!r}.\n{hint}')

matplotlib.rcParams['font.family'] = 'serif'
matplotlib.rcParams['font.serif'] = ['Times New Roman', 'Times', 'Liberation Serif',
                                     'Nimbus Roman', 'TeX Gyre Termes', 'STIXGeneral']
matplotlib.rcParams['mathtext.fontset'] = 'stix'

EARTH_RADIUS_M = 6.371e6

TRACE_FILE = 'leo-sat-trace.csv'
CONFIG_FILE = 'config.json'

# Natural Earth 1:110m land polygons.
LAND_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                         'assets', 'ne_110m_land.geojson')

SHELL_COLOURS = ['#2a78d6', '#eb6834', '#1baf7a']
C_OTHER = '#8a8982'      # orbital shells past the third, folded together
C_ORIGIN = '#0b0b0b'     # the area of interest
C_GRAT = '#c9c8bf'       # graticule
C_LAND = '#e6e5dd'       # basemap, recessive so the tracks stay on top
C_COAST = '#b9b8b0'
C_INK = '#0b0b0b'
C_INK2 = '#52514e'
SURFACE = '#fcfcfb'

WRAP_DEG = 180.0


def read_csv(path):
    if not os.path.exists(path) or os.path.getsize(path) == 0:
        return pd.DataFrame()
    df = pd.read_csv(path)
    if df.columns.inferred_type == 'string':
        df.columns = df.columns.str.strip()
    return df


def find_result_folders(results_root):
    runs = []
    if not os.path.isdir(results_root):
        return runs
    for item in sorted(os.listdir(results_root)):
        folder = os.path.join(results_root, item)
        if os.path.exists(os.path.join(folder, TRACE_FILE)):
            runs.append((item, folder))
    return runs


def choose_folder_interactively(results_root):
    runs = find_result_folders(results_root)
    if not runs:
        print(f"No runs with a {TRACE_FILE} found under '{results_root}'.")
        return None

    print('\nAvailable result folders:')
    print('-' * 60)
    for i, (name, _) in enumerate(runs, 1):
        print(f'{i:3d}. {name}')

    while True:
        try:
            choice = input(f'\nSelect folder (1-{len(runs)}): ').strip()
        except (KeyboardInterrupt, EOFError):
            print('\nCancelled.')
            return None
        try:
            index = int(choice) - 1
        except ValueError:
            print('Please enter a number.')
            continue
        if 0 <= index < len(runs):
            print(f'Selected: {runs[index][0]}')
            return runs[index][1]
        print(f'Please enter a number between 1 and {len(runs)}.')


def load_config(folder):
    """The scenario JSON the run saved, or an empty dict. It keeps its comments."""
    path = os.path.join(folder, CONFIG_FILE)
    if not os.path.exists(path):
        return {}
    try:
        with open(path) as f:
            return jstyleson.load(f)
    except ValueError as exc:
        print(f'  warning: could not parse {CONFIG_FILE}: {exc}')
        return {}


def constellation_blocks(config):
    """The !constellation definitions of the scenario, in declaration order."""
    blocks = []
    for sat in config.get('leo-sats', []):
        if isinstance(sat, dict) and '!constellation' in sat:
            blocks.append(sat['!constellation'])
    return blocks


def parse_origin(origin):
    """(latitude, longitude) of an `origin` object, or None if it is not one."""
    if isinstance(origin, dict) and 'latitude' in origin and 'longitude' in origin:
        return float(origin['latitude']), float(origin['longitude'])
    return None


def parse_override(text):
    """(latitude, longitude) of a "LAT,LON" command-line value."""
    lat, _, lon = text.partition(',')
    return float(lat), float(lon)


def nested_origin(*levels):
    """The innermost origin among `levels`, listed from the innermost outwards.

    This is the precedence the expander applies: orbit block, then !constellation,
    then the top-level key.
    """
    for level in levels:
        origin = parse_origin(level.get('origin')) if isinstance(level, dict) else None
        if origin is not None:
            return origin
    return None


def any_origin(config):
    """The first origin named anywhere in the scenario, or None."""
    for block in constellation_blocks(config):
        for orbit in block.get('orbits', []) + [block.get('orbit')]:
            origin = nested_origin(orbit, block)
            if origin is not None:
                return origin
    return parse_origin(config.get('origin'))


def shell_of_each_node(config, nodes):
    """Map every traced satellite onto the orbital shell that generated it.

    `!constellation` emits its satellites shell by shell, so the shells partition
    the satellite node ids in creation order. Returns (labels, index per node,
    origin per shell), or (None, None, None) when the config does not describe the
    run's satellites. A shell's origin is None when nothing anchors it.
    """
    shells = []
    for block in constellation_blocks(config):
        if block.get('distribution') == 'uniform-orbits':
            for orbit in block.get('orbits', []):
                count = int(orbit['orbits-per-longitude']) * int(orbit['sats-per-orbit'])
                shells.append((f"{orbit['height']:g} km, {orbit['inclination']:g}° incl.",
                               count, nested_origin(orbit, block, config)))
        elif block.get('distribution') == 'one':
            orbit = block.get('orbit', {})
            shells.append((f"{orbit.get('altitude', 0):g} km, "
                           f"{orbit.get('inclination', 0):g}° incl.", 1,
                           nested_origin(orbit, block, config)))

    if sum(count for _, count, _ in shells) != len(nodes):
        return None, None, None

    labels = [label for label, _, _ in shells]
    origins = [origin for _, _, origin in shells]
    index = {}
    cursor = 0
    for shell, (_, count, _) in enumerate(shells):
        for node in nodes[cursor:cursor + count]:
            index[node] = shell
        cursor += count
    return labels, index, origins


def fold_shells(labels):
    """Colour per shell, folding everything past the third into one grey 'Other'."""
    if labels is None:
        return ['Satellites'], [C_OTHER], lambda shell: 0
    if len(labels) <= len(SHELL_COLOURS):
        return labels, SHELL_COLOURS[:len(labels)], lambda shell: shell

    kept = len(SHELL_COLOURS) - 1
    return (labels[:kept] + ['Other orbital shells'],
            SHELL_COLOURS[:kept] + [C_OTHER],
            lambda shell: min(shell, kept))


def split_at_wrap(lon, lat):
    """Yield (lon, lat) runs, cut wherever the track crosses the antimeridian."""
    cuts = np.flatnonzero(np.abs(np.diff(lon)) > WRAP_DEG) + 1
    for piece_lon, piece_lat in zip(np.split(lon, cuts), np.split(lat, cuts)):
        if len(piece_lon) > 1:
            yield piece_lon, piece_lat


def elevation_over(origin, positions):
    """Elevation angle, in degrees, of ECEF `positions` seen from `origin`."""
    lat, lon = np.radians(origin)
    normal = np.array([np.cos(lat) * np.cos(lon),
                       np.cos(lat) * np.sin(lon),
                       np.sin(lat)])
    delta = positions - normal * EARTH_RADIUS_M
    distance = np.linalg.norm(delta, axis=1)
    distance[distance == 0] = np.nan
    return np.degrees(np.arcsin(delta @ normal / distance))


def load_land():
    """(outer rings, holes) of the land polygons as (N, 2) lon/lat arrays.

    Both lists are empty when the asset is missing.
    """
    if not os.path.exists(LAND_FILE):
        print(f'  note: {LAND_FILE} not found, drawing the map without land.')
        return [], []
    with open(LAND_FILE) as f:
        features = jstyleson.load(f)['features']
    outers, holes = [], []
    for feature in features:
        geometry = feature['geometry']
        polygons = ([geometry['coordinates']] if geometry['type'] == 'Polygon'
                    else geometry['coordinates'])
        for polygon in polygons:
            outers.append(np.asarray(polygon[0], dtype=float))
            holes.extend(np.asarray(ring, dtype=float) for ring in polygon[1:])
    return outers, holes


def draw_map(ax, tracks, starts, origins, colours):
    ax.set_facecolor(SURFACE)
    ax.set_xlim(-180, 180)
    ax.set_ylim(-90, 90)
    ax.set_aspect('equal')
    ax.set_xticks(range(-180, 181, 60))
    ax.set_yticks(range(-90, 91, 30))
    # Holes (inland seas) are painted back in the map surface on top of the land,
    # which needs no assumption about the winding order of the source rings.
    outers, holes = load_land()
    ax.add_collection(PolyCollection(outers, facecolors=C_LAND, edgecolors=C_COAST,
                                     linewidths=0.5, zorder=0))
    ax.add_collection(PolyCollection(holes, facecolors=SURFACE, edgecolors=C_COAST,
                                     linewidths=0.5, zorder=0))
    ax.grid(True, color=C_GRAT, lw=0.6, zorder=1)
    ax.axhline(0, color=C_GRAT, lw=1.2, zorder=1)
    ax.tick_params(colors=C_INK2, labelsize=9)
    for side in ax.spines.values():
        side.set_color(C_GRAT)
    ax.set_xlabel('Longitude [°]', color=C_INK2, fontsize=9.5)
    ax.set_ylabel('Latitude [°]', color=C_INK2, fontsize=9.5)

    # A few tracks are read individually; a full constellation is read as a texture,
    # so the ink thins out as the plane fills up.
    alpha = 0.9 if len(tracks) <= 4 else 0.45
    for colour, lon, lat in tracks:
        for piece_lon, piece_lat in split_at_wrap(lon, lat):
            ax.plot(piece_lon, piece_lat, color=colour, lw=0.9, alpha=alpha,
                    solid_capstyle='round', zorder=2)

    for colour, lon, lat in starts:
        ax.plot(lon, lat, marker='o', ms=5.5, lw=0, color=colour,
                markeredgecolor=SURFACE, markeredgewidth=1.2, zorder=3)

    for (lat, lon), colour in origins:
        ax.plot(lon, lat, marker='*', ms=17, lw=0, color=colour,
                markeredgecolor=SURFACE, markeredgewidth=1.4, zorder=4)
        ax.annotate(f'{lat:.2f}°, {lon:.2f}°', xy=(lon, lat), xytext=(7, 7),
                    textcoords='offset points', color=C_INK, fontsize=9,
                    zorder=4)


def draw_elevation(ax, times, curves, colours, own_origin):
    ax.set_facecolor(SURFACE)
    ax.grid(True, color=C_GRAT, lw=0.6, zorder=0)
    ax.tick_params(colors=C_INK2, labelsize=9)
    for side in ax.spines.values():
        side.set_color(C_GRAT)
    ax.set_xlabel('Simulated time [s]', color=C_INK2, fontsize=9.5)
    ax.set_ylabel('Best elevation over\n' + ('its own origin' if own_origin else 'origin')
                  + ' [°]', color=C_INK2, fontsize=9.5)
    ax.set_ylim(-5, 92)

    for key, elevation in curves:
        ax.plot(times, elevation, color=colours[key], lw=2.0,
                solid_capstyle='round', zorder=2)



def main(argv=None):
    parser = argparse.ArgumentParser(
        description='Ground tracks of a LEO constellation and its coverage of '
                    'the scenario origin.')
    parser.add_argument('results_dir', nargs='?',
                        help='Run directory holding leo-sat-trace.csv')
    parser.add_argument('--origin',
                        help='"LAT,LON" to use for every shell instead of the '
                             'origins in config.json')
    parser.add_argument('--output',
                        help='PNG to write (default: <results_dir>/leo-groundtrack.png)')
    parser.add_argument('--dpi', type=int, default=160)
    args = parser.parse_args(argv)

    here = os.path.dirname(os.path.abspath(__file__))
    if args.results_dir is None:
        args.results_dir = choose_folder_interactively(
            os.path.join(here, os.pardir, 'results'))
        if args.results_dir is None:
            return 1
    if not os.path.isdir(args.results_dir):
        sys.exit(f'error: {args.results_dir} is not a directory.')

    trace = read_csv(os.path.join(args.results_dir, TRACE_FILE))
    if trace.empty:
        sys.exit(f'error: no {TRACE_FILE} in {args.results_dir}. '
                 'The scenario needs at least one entry under "leo-sats".')

    config = load_config(args.results_dir)
    nodes = sorted(trace['Node'].unique())
    labels, shell_of, shell_origins = shell_of_each_node(config, nodes)
    if labels is None:
        print('  note: could not match config.json to the traced satellites, '
              'drawing them as one group.')
        shell_origins = [any_origin(config)]
    if args.origin:
        shell_origins = [parse_override(args.origin)] * len(shell_origins)
    # Shells anchored on different points are told apart by their origin, which also
    # keeps two shells with the same height and inclination from sharing a label.
    if labels is not None and len({o for o in shell_origins if o is not None}) > 1:
        labels = [label if origin is None
                  else f'{label} — origin {origin[0]:.2f}°, {origin[1]:.2f}°'
                  for label, origin in zip(labels, shell_origins)]
    labels, colours, slot = fold_shells(labels)

    if all(origin is None for origin in shell_origins):
        print('  note: no "origin" in the scenario, drawing the tracks alone.')

    # One star per distinct origin. It takes its shell's colour when shells are
    # anchored on different points, so each star reads with its own tracks; a point
    # shared by several colours, or the only point there is, stays in plain ink.
    slots_on = {}
    for shell, origin in enumerate(shell_origins):
        if origin is not None:
            slots_on.setdefault(origin, set()).add(slot(shell))
    several = len(slots_on) > 1
    origins = [(origin, colours[next(iter(keys))] if several and len(keys) == 1
                else C_ORIGIN)
               for origin, keys in slots_on.items()]

    tracks, starts, curves = [], [], []
    times = np.sort(trace['Time'].unique())
    best = {}
    for node, rows in trace.groupby('Node', sort=True):
        rows = rows.sort_values('Time')
        shell = shell_of[node] if shell_of else 0
        key = slot(shell)
        tracks.append((colours[key], rows['Longitude'].to_numpy(float),
                       rows['Latitude'].to_numpy(float)))
        starts.append((colours[key], float(rows['Longitude'].iloc[0]),
                       float(rows['Latitude'].iloc[0])))

        origin = shell_origins[shell]
        if origin is None:
            continue
        # A curve is the best any satellite of that colour does over the origin its
        # own shell is anchored on, so it reads as "what that area is offered".
        elevation = pd.Series(
            elevation_over(origin, rows[['X', 'Y', 'Z']].to_numpy(float)),
            index=rows['Time'].to_numpy(float)).reindex(times)
        best[key] = elevation if key not in best else np.fmax(best[key], elevation)

    for key in sorted(best):
        curves.append((key, best[key].to_numpy(float)))

    handles = [Line2D([], [], color=colour, marker='o', lw=2.0, markersize=6,
                      label=label)
               for label, colour in zip(labels, colours)]
    if origins:
        handles.append(Line2D([], [], color=C_ORIGIN, marker='*', lw=0, markersize=11,
                              label='Origin of each shell, in its colour' if several
                              else 'Area of interest (origin)'))
    handles.append(Line2D([], [], color=C_INK2, marker='o', lw=0, markersize=6,
                          markeredgecolor=SURFACE, markeredgewidth=1.2,
                          label='Position at the start of the run'))

    rows = 2 if curves else 1
    # The map keeps an equal aspect, so the figure is sized to the 2:1 box it needs
    # and the rest of the height is spent on the elevation panel and the legend. The
    # legend sits in a strip of its own, as tall as the rows it will take.
    height = 8.4 if curves else 6.0
    legend_rows = math.ceil(len(handles) / (1 if several else 2))
    bottom = (0.75 + 0.22 * legend_rows) / height

    fig = plt.figure(figsize=(9.2, height), facecolor=SURFACE)
    grid = fig.add_gridspec(rows, 1, height_ratios=[2, 1][:rows],
                            left=0.09, right=0.98, top=0.92, bottom=bottom,
                            hspace=0.24)

    draw_map(fig.add_subplot(grid[0]), tracks, starts, origins, colours)
    if curves:
        draw_elevation(fig.add_subplot(grid[1]), times, curves, colours, several)

    run = os.path.basename(os.path.normpath(args.results_dir))
    fig.text(0.5, 0.985, f'Constellation ground tracks — {run}', color=C_INK,
             fontsize=13, ha='center', va='top')

    ncol = 1 if several else 2
    fig.legend(handles=handles, loc='lower center', ncol=ncol, frameon=True,
               facecolor='white', edgecolor=C_GRAT, framealpha=1.0,
               borderpad=0.8, fontsize=8.5, labelcolor=C_INK2,
               bbox_to_anchor=(0.5, 0.005))

    path = args.output or os.path.join(args.results_dir, 'leo-groundtrack.png')
    fig.savefig(path, dpi=args.dpi, facecolor=SURFACE)
    plt.close(fig)

    print(f'{len(nodes)} satellites, {len(times)} samples over '
          f'{times[-1] - times[0]:.0f} s  ->  {path}')
    for key, curve in curves:
        print(f'  {labels[key]}: best elevation over its origin '
              f'{np.nanmax(curve):.2f}° (first sample at t = {times[0]:g} s)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
