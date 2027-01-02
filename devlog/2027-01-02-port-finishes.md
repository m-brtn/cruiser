# 2027-01-02: the port seen close

The maintainer laid a picture of the car park and a road tractor beside the same frame made more real by an image model and asked for its details, textures and materials. The sky and
the colours of the picture were to stay as they are. So nothing in the light, the exposure or the grading has changed.

## What made the difference

- **Cars.** The old saloon was a smooth body with painted lamps. The new one has pressed panels with gaps, lamps with bowls behind a clear lens, a cabin to look into, tyres with lettering and
  a badge. Lacquer, flakes, orange peel and dust come from the shader. Some have covers on their wheels, some alloys, some a plain bumper.
- **Road tractor.** A cab with real gaps, a grille with a mesh behind it, tank, steps, air bottles, hoses and a fifth wheel. Hauliers, beacons, a painted bumper and a door from another lorry go by
  lot. The first painted bumper was thinned apart from the one under it, which came through in black shards. Both have the same triangles now.
- **Small cars, minibus and pickup.** The hatchback, a tall town car and an estate share the workshop of the saloon and have faces, lamps and wheels of their own. The shared taxi has a cloth on
  its dash and luggage on its roof, the pickup sacks, cans, rope or a tool box in its bed.
- **Lorries and trailers.** The dropside lorry carries sacks under a net, blocks, sawn pine or nothing. Trailers have painted frames in several colours and legs that are down when they stand alone.
- **Glass and chips.** Dust on a pane was a sprinkle of bright specks, which looked like snow. It is a film with the marks of dried drops now. A stone chip on a nose has a hard edge and shows primer.
- **Ground.** At two metres a stone of the asphalt had one texel. A sheet is 1.28 m now and is laid in pieces that do not repeat. Cracks, joints, tyre marks and oil are drawn by the game.
- **Boxes, sheds and posts.** Rust starts where the frame is welded and water stands. Zinc is dull, doors have cams, keepers and gaskets, and no two boxes of one line have the same age.

The makes, hauliers and plates are invented. Measures come from drawings and data sheets, and Saltwind's `docs/port` lists all sources and estimates:
[Axio](https://getoutlines.com/blueprints/7498/2007-toyota-axio-e140-sedan-blueprints) and [Cerato](https://getoutlines.com/blueprints/8767/2007-kia-cerato-sedan-blueprints) for the saloon,
[Volvo FM 4x2](https://stpi.it.volvo.com/STPIFiles/Volvo/ModelRange/fm42t1a_gbr_eng.pdf) for the tractor,
[galvanised steel and its weathering](https://galvanizeit.org/education-and-resources/publications/hot-dip-galvanized-steel-appearance-and-weathering),
[box doors](https://commons.wikimedia.org/wiki/File:ISO-Container_Right-Door.jpg) and a [container yard](https://commons.wikimedia.org/wiki/File:Container_yard_in_Port_Of_Chittagong.JPG).

## Cases folded like a flag

Every part of the port got a number of its own in `custom.w`, so that no two boxes wear alike. The cases, racks, drums and forklifts are borrowed
from the yard, and the shader of the yard takes that number for a flag from 0.5 on: half of them stood there as brown shards beside a whole shadow.
Borrowed parts have no such number any more.

## Cost

The car park in the frame of the maintainer, 1600 x 900, all settings as they start: 33.2 ms before and 35.4 ms after, in turns on the same Mac. The whole lot from above: 22.4 and 24.0 ms.

## Checks

`import_port.py --check`, `port_site`, `port_night`, `bay_surf`, `isles_port`, `isles_port_night`, `isles_port_ships`, `isles_port_contacts`,
`isles_ship_contacts`, `island_map` and one scenario of the map editor. Looked at: the car park, the lorry park, the apron and the
stacks by day, in low sun, at night and in rain.

## Still to come

The coach, the reach stacker and the wheel loader are the older models. No door opens and no lamp of a parked vehicle burns. All tyres read the same size.
