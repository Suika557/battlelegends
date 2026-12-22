import fs from 'node:fs';
import {gameSchema} from '../public/model.mjs';

const target=new URL('../weapon_schema.generated.json',import.meta.url);
fs.writeFileSync(target,JSON.stringify(gameSchema(),null,2)+'\n','utf8');
