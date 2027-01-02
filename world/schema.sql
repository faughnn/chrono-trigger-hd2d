PRAGMA foreign_keys=ON;
PRAGMA user_version=2;

CREATE TABLE metadata(key TEXT PRIMARY KEY, value TEXT NOT NULL);
CREATE TABLE eras(era TEXT PRIMARY KEY);
CREATE TABLE locations(id INTEGER PRIMARY KEY, era TEXT REFERENCES eras, name TEXT NOT NULL, UNIQUE(era,name));
CREATE TABLE scenes(
 id TEXT PRIMARY KEY, name TEXT NOT NULL, kind TEXT NOT NULL, scope TEXT NOT NULL,
 parent TEXT REFERENCES scenes, location INTEGER REFERENCES locations, bead TEXT UNIQUE NOT NULL
);
CREATE TABLE reviews(
 scene TEXT PRIMARY KEY REFERENCES scenes, status TEXT NOT NULL, score REAL CHECK(score BETWEEN 0 AND 100),
 marks TEXT NOT NULL, checks TEXT NOT NULL, revision TEXT, evidence TEXT, findings TEXT
);
CREATE TABLE maps(scene TEXT PRIMARY KEY REFERENCES scenes, layout TEXT NOT NULL, palette INTEGER,
 script INTEGER, limits TEXT NOT NULL, signals TEXT NOT NULL);
CREATE TABLE travel(source TEXT REFERENCES maps, target TEXT REFERENCES scenes, kind TEXT,
 PRIMARY KEY(source,target,kind)) WITHOUT ROWID;
CREATE TABLE tilesets(id TEXT PRIMARY KEY, kind TEXT NOT NULL);
CREATE TABLE categories(name TEXT PRIMARY KEY);
CREATE TABLE tiles(
 tileset TEXT REFERENCES tilesets, tile INTEGER, signature TEXT NOT NULL, ink INTEGER,
 priority_cells INTEGER, animated INTEGER, label TEXT, category TEXT REFERENCES categories, evidence TEXT,
 PRIMARY KEY(tileset,tile)
) WITHOUT ROWID;
-- A shared layout holds one copy of the cell positions even when scripts or artwork change.
CREATE TABLE planes(id TEXT PRIMARY KEY, width INTEGER NOT NULL, height INTEGER NOT NULL);
CREATE TABLE cells(plane TEXT REFERENCES planes, x INTEGER, y INTEGER, tile INTEGER NOT NULL,
 ground INTEGER REFERENCES ground_types, PRIMARY KEY(plane,y,x)) WITHOUT ROWID;
CREATE TABLE ground_types(id INTEGER PRIMARY KEY, shape INTEGER, push_direction INTEGER, push_step INTEGER,
 door INTEGER, upper_priority INTEGER, battle_blocked INTEGER, level_a INTEGER, apart_a INTEGER,
 level_b INTEGER, apart_b INTEGER, lower_priority INTEGER, object_blocked INTEGER, fully_blocked INTEGER);
CREATE TABLE layers(scene TEXT REFERENCES maps, layer INTEGER, plane TEXT REFERENCES planes,
 tileset TEXT REFERENCES tilesets, aligned INTEGER NOT NULL, PRIMARY KEY(scene,layer)) WITHOUT ROWID;
CREATE VIEW tile_occurrences AS
 SELECT l.scene,l.layer,l.tileset,c.tile,c.x,c.y,c.ground FROM layers l JOIN cells c ON c.plane=l.plane;
CREATE TABLE tile_usage(scene TEXT REFERENCES maps, layer INTEGER, tileset TEXT, tile INTEGER,
 placements INTEGER NOT NULL, in_window INTEGER, FOREIGN KEY(tileset,tile) REFERENCES tiles,
 PRIMARY KEY(scene,layer,tile)) WITHOUT ROWID;
CREATE INDEX usage_by_art ON tile_usage(tileset,tile);
CREATE TABLE tile_patterns(scope TEXT, tileset TEXT, tile INTEGER, sites INTEGER, blocked INTEGER,
 backgrounds INTEGER, overlap INTEGER, partners TEXT, suggested INTEGER, flags TEXT,
 FOREIGN KEY(tileset,tile) REFERENCES tiles, PRIMARY KEY(scope,tileset,tile)) WITHOUT ROWID;

CREATE TABLE materials(name TEXT PRIMARY KEY);
CREATE TABLE object_types(name TEXT PRIMARY KEY, category TEXT REFERENCES categories,
 material TEXT REFERENCES materials, model_target INTEGER NOT NULL, light TEXT);
CREATE TABLE conversion_rules(id TEXT PRIMARY KEY, method TEXT NOT NULL, evidence TEXT NOT NULL);
CREATE TABLE object_variants(id TEXT PRIMARY KEY, family TEXT NOT NULL REFERENCES object_types,
 tileset TEXT REFERENCES tilesets, front TEXT, rule TEXT NOT NULL REFERENCES conversion_rules);
CREATE TABLE instances(
 id TEXT PRIMARY KEY, scene TEXT NOT NULL REFERENCES maps, variant TEXT REFERENCES object_variants,
 site TEXT NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, width INTEGER NOT NULL, height INTEGER NOT NULL,
 pattern TEXT, origin TEXT NOT NULL, confidence TEXT NOT NULL, UNIQUE(scene,id)
);
CREATE INDEX instances_by_scene ON instances(scene);
CREATE TABLE relationships(
 scene TEXT NOT NULL, child TEXT PRIMARY KEY, relation TEXT NOT NULL, anchor TEXT, parent TEXT,
 evidence TEXT NOT NULL, CHECK ((anchor IS NULL) != (parent IS NULL)), CHECK(child!=parent),
 FOREIGN KEY(scene,child) REFERENCES instances(scene,id), FOREIGN KEY(scene,parent) REFERENCES instances(scene,id)
);
CREATE TABLE observations(
 id INTEGER PRIMARY KEY, scene TEXT REFERENCES scenes, instance TEXT REFERENCES instances,
 property TEXT NOT NULL, value TEXT NOT NULL, basis TEXT NOT NULL, source TEXT NOT NULL
);
CREATE TABLE captures(route TEXT, tick INTEGER, scene TEXT REFERENCES scenes, mode TEXT,
 scroll_x INTEGER, scroll_y INTEGER, brightness INTEGER,
 PRIMARY KEY(route,tick)) WITHOUT ROWID;
CREATE TABLE model_evidence(instance TEXT REFERENCES instances, route TEXT, tick INTEGER,
 proof TEXT NOT NULL, reviewed INTEGER NOT NULL DEFAULT 0, FOREIGN KEY(route,tick) REFERENCES captures,
 PRIMARY KEY(instance,route,tick)) WITHOUT ROWID;
CREATE VIEW objects AS
 SELECT i.*,v.family,v.rule,t.category,t.material,t.model_target,t.light,
 r.relation,r.anchor,r.parent,r.evidence AS support_basis,
 EXISTS(SELECT 1 FROM model_evidence WHERE instance=i.id) AS modeled,
 EXISTS(SELECT 1 FROM model_evidence WHERE instance=i.id AND reviewed) AS verified
 FROM instances i LEFT JOIN object_variants v ON i.variant=v.id
 LEFT JOIN object_types t ON t.name=v.family LEFT JOIN relationships r ON r.child=i.id;
CREATE TABLE coverage(scope TEXT, metric TEXT, numerator INTEGER NOT NULL, denominator INTEGER NOT NULL,
 CHECK(numerator>=0 AND numerator<=denominator), PRIMARY KEY(scope,metric)) WITHOUT ROWID;
CREATE TABLE leads(
 scope TEXT, tileset TEXT, tile INTEGER, scene TEXT REFERENCES maps, site TEXT, x INTEGER, y INTEGER,
 FOREIGN KEY(scope,tileset,tile) REFERENCES tile_patterns, PRIMARY KEY(scope,scene,x,y)
) WITHOUT ROWID;
CREATE TABLE checkpoints(scene TEXT REFERENCES scenes, route TEXT, tick INTEGER, title TEXT,
 PRIMARY KEY(route,tick)) WITHOUT ROWID;
-- Optional private thumbnails for the offline viewer.
CREATE TABLE artwork(tileset TEXT, tile INTEGER, scene TEXT REFERENCES maps, png BLOB NOT NULL,
 FOREIGN KEY(tileset,tile) REFERENCES tiles, PRIMARY KEY(tileset,tile)) WITHOUT ROWID;
CREATE TABLE samples(tileset TEXT, tile INTEGER, scene TEXT REFERENCES maps, x INTEGER, y INTEGER, png BLOB NOT NULL,
 FOREIGN KEY(tileset,tile) REFERENCES tiles, PRIMARY KEY(tileset,tile,scene,x,y)) WITHOUT ROWID;
