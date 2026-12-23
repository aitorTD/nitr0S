// Saca de firmware/nucleo/fuente_temas.c las letras de mapa de bits de Clásico y Windows 95
// y las deja en letras.js. Así esos dos diseños usan, punto por punto, lo que ya lleva el aparato.
import fs from 'fs';
const aqui = new URL('.', import.meta.url).pathname;
const c = fs.readFileSync(aqui + '../../firmware/nucleo/fuente_temas.c', 'utf8');
const quiero = ['clasica_titulo', 'clasica', 'clasica_dato', 'clasica_contador',
  'ventanas', 'ventanas_titulo', 'ventanas_dato', 'ventanas_reloj', 'ventanas_contador'];
const sal = {};
for (const n of quiero) {
  const bits = c.match(new RegExp(`n0_fuente_${n}_bits\\[\\] = \\{([^}]*)\\}`))[1].match(/0x[0-9A-F]+/g).map(Number);
  const gl = [...c.match(new RegExp(`n0_fuente_${n}_glifos\\[\\] = \\{([\\s\\S]*?)\\n\\};`))[1].matchAll(/\{([^}]*)\}/g)]
    .map(m => m[1].split(',').map(Number));
  const de = k => +c.match(new RegExp(`n0_fuente_${n} = \\{[\\s\\S]*?\\.${k} = (\\d+)`))[1];
  sal[n] = { alto: de('alto_linea'), asc: de('ascenso'), g: Object.fromEntries(gl.map(([cp, ...r]) => [cp, r])),
    b: Buffer.from(bits).toString('base64') };
}
fs.writeFileSync(aqui + 'letras.js', '// GENERADO por letras.mjs\nwindow.LETRAS=' + JSON.stringify(sal) + ';\n');
