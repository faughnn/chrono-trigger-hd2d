-- Only in local builds. Complete maps, collision records and decoded artwork.
CREATE TABLE cells(plane TEXT REFERENCES planes, x INTEGER, y INTEGER, tile INTEGER NOT NULL,
 ground INTEGER REFERENCES ground_types, PRIMARY KEY(plane,y,x)) WITHOUT ROWID;
CREATE TABLE ground_types(id INTEGER PRIMARY KEY, shape INTEGER, push_direction INTEGER, push_step INTEGER,
 door INTEGER, upper_priority INTEGER, battle_blocked INTEGER, level_a INTEGER, apart_a INTEGER,
 level_b INTEGER, apart_b INTEGER, lower_priority INTEGER, object_blocked INTEGER, fully_blocked INTEGER);
CREATE VIEW tile_occurrences AS
 SELECT l.scene,l.layer,l.tileset,c.tile,c.x,c.y,c.ground FROM layers l JOIN cells c ON c.plane=l.plane;
-- Optional private thumbnails for the offline viewer.
CREATE TABLE artwork(tileset TEXT, tile INTEGER, scene TEXT REFERENCES maps, png BLOB NOT NULL,
 FOREIGN KEY(tileset,tile) REFERENCES tiles, PRIMARY KEY(tileset,tile)) WITHOUT ROWID;
CREATE TABLE samples(tileset TEXT, tile INTEGER, scene TEXT REFERENCES maps, x INTEGER, y INTEGER, png BLOB NOT NULL,
 FOREIGN KEY(tileset,tile) REFERENCES tiles, PRIMARY KEY(tileset,tile,scene,x,y)) WITHOUT ROWID;
