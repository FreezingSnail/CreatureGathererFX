import fs from 'node:fs';

// Offline-friendly front portraits, ordered by the same zero-based IDs used by
// data/json/creatures.json. Keep assets as-is; encode the reviewed PNG files.
export function readLureIcons() {
  const creatures = JSON.parse(fs.readFileSync('data/json/creatures.json', 'utf8'));
  if (creatures.length !== 128) throw new Error(`Expected 128 creatures, got ${creatures.length}`);
  return creatures.map((creature, id) => {
    if (creature.id !== id) throw new Error(`Creature roster is not ID ordered at ${id}`);
    const name = creature.name.toLowerCase();
    const file = `docs/assets/battle-sprites48/48x48/${id}-${name}-front_48x48.png`;
    const png = fs.readFileSync(file);
    return `data:image/png;base64,${png.toString('base64')}`;
  });
}
