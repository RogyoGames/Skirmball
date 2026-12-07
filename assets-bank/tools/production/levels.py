"""Revision-checked level storage. An unfinished but structurally valid draft can be saved."""
from hashlib import sha256
from pathlib import Path
from threading import RLock
import json
from jsonschema import Draft202012Validator
from .files import contained, identifier, read_json, write_json

SCHEMA = Path(__file__).resolve().parents[2] / "schemas/level.schema.json"
VALIDATOR = Draft202012Validator(read_json(SCHEMA))

class LevelConflict(ValueError):
    pass

class Levels:
    def __init__(self, directory, starters=None):
        self.directory = Path(directory)
        self.starters = Path(starters) if starters else None
        self.lock = RLock()

    def list(self):
        with self.lock:
            keys = {path.stem for path in self.directory.glob('*.json')}
            if self.starters:
                keys.update(path.stem for path in self.starters.glob('*.json'))
            docs = [self.read(key) for key in keys]
        return sorted([{'id': d['id'], 'name': d['name'], 'revision': d['revision']} for d in docs],
                      key=lambda d: (d['name'].casefold(), d['id']))

    def read(self, key):
        identifier(key)
        path = self.directory / (key + '.json')
        if not path.exists() and not (self.starters and (self.starters / (key + '.json')).is_file()):
            raise FileNotFoundError(key)
        if self.starters and not path.exists():
            value = read_json(contained(self.starters, key + '.json'))
            value['revision'] = sha256(json.dumps(value, sort_keys=True, allow_nan=False).encode()).hexdigest()
            return value
        return read_json(contained(self.directory, key + '.json'))

    def save(self, data, expected):
        if not isinstance(data, dict) or data.get('schema') != 1:
            raise ValueError('Format de niveau inconnu.')
        key = identifier(data.get('id'))
        name = data.get('name')
        if not isinstance(name, str) or not name.strip() or len(name) > 120 or len(key) > 80:
            raise ValueError('Nom ou identifiant de niveau invalide.')
        body = {'schema': 1, 'id': key, 'name': name.strip(), 'plan': data.get('plan')}
        error = next(VALIDATOR.iter_errors(body), None)
        if error:
            location = '/'.join(str(part) for part in error.absolute_path) or 'niveau'
            raise ValueError('Valeur de niveau invalide dans ' + location + '.')
        blob = json.dumps(body,sort_keys=True,allow_nan=False).encode()
        if len(blob)>1_000_000: raise ValueError('Le niveau dépasse 1 Mo.')
        revision = sha256(blob).hexdigest()
        with self.lock:
            self.directory.mkdir(parents=True,exist_ok=True)
            target = contained(self.directory,key+'.json',exists=False)
            old = self.read(key)['revision'] if target.exists() or self.starters and (self.starters / (key + '.json')).is_file() else None
            if old != expected and old != revision:
                raise LevelConflict('Ce niveau a changé. Recharge-le ou enregistre une copie.')
            body['revision']=revision
            write_json(target,body)
        return body
