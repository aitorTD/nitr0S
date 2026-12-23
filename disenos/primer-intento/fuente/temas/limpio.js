{
  const cab = (t, m = '') => `<div class="abs g" style="left:28px;top:36px">${t}</div><div class="abs" style="right:28px;top:14px">${bat()}</div>${m ? `<div class="abs" style="right:28px;top:52px">${m}</div>` : ''}`;
  TEMAS.limpio = {
    inicio: () => { const [p, ...r] = RECUERDA; return `<div class="abs g" style="left:28px;top:22px">${HORA}</div><div class="abs" style="right:28px;top:22px">${bat()}</div>
      <div class="abs" style="left:28px;top:78px">${FECHA}</div><div class="abs" style="left:28px;top:104px">${GRADOS} ${CIELO}</div>
      <ul class="rec"><li class="g dos" style="height:auto;display:-webkit-box;-webkit-line-clamp:3;margin-right:-8px">${p[0]}</li><li class="v" style="height:34px;margin:8px 0 30px"><em>${p[1]}</em></li>${r.map(([t, c, v]) => `<li class="${v ? 'v' : ''}"><span class="uno">${t}</span><em>${c}</em></li>`).join('')}</ul>
      <div class="apps">${APPS.map((a, i) => `<div class="${i ? '' : 'sel'}">${a}</div>`).join('')}</div><div class="abs" style="left:28px;bottom:22px">${logo(2)}</div><div class="abs" style="right:28px;bottom:22px;line-height:26px">${SINC}</div>`; },
    compra: () => cab('Lista de la compra', '4/6') + COMPRA.map(([t, h, c], i) => `${c ? `<div class="cur" style="top:${104 + i * 64}px;height:44px"></div>` : ''}<div class="fila ${h ? 'h' : ''}" style="top:${94 + i * 64}px"><u></u><span class="t">${t}</span></div>`).join('') + barra('compra'),
    enfoque: () => `<div class="pest"><b>Enfoque</b><span>Descanso</span><span>Descanso largo</span></div><div class="min">${Array.from({ length: BLOQUE }, (_, i) => `<u class="${i < BLOQUE - QUEDAN ? 'ya' : ''}"></u>`).join('')}</div>
      <div class="abs g" style="left:28px;top:556px">${QUEDAN} minutos</div><div class="abs" style="left:28px;top:608px">hasta las 22:50</div><div class="abs" style="left:28px;top:664px">0 de 4 hasta el descanso largo</div>` + barra('enfoque'),
    calendario: () => cab(`${MES} ${ANO}`) + `<div class="rej">${DIAS.map(d => `<div class="w">${d}</div>`).join('')}${SEMANAS.flat().map((d, i) => `<div class="${d === HOY ? 'hoy' : ''} ${i % 7 > 4 ? 'f' : ''}">${d || ''}${COSAS[d] ? `<u style="width:${COSAS[d] > 1 ? 18 : 6}px"></u>` : ''}</div>`).join('')}</div><div class="abs" style="left:28px;top:408px">Hoy, miércoles 30 dic</div>` +
      AGENDA.map(([, q, l, a, b], i) => `<div class="ev" style="top:${450 + [0, 70, 140, 184][i]}px"><span class="h">${i ? a : 'Todo el día'}${b ? `<em>${b}</em>` : ''}</span><span class="q"><span class="uno" style="display:block">${q}</span>${l ? `<em>${l}</em>` : ''}</span></div>`).join('') + barra('calendario'),
    noticias: () => cab('Noticias', '5/6') + `<div class="cur" style="top:100px;height:138px"></div>` + NOTICIAS.map(([f, d, t, r], i) => `<div class="no" style="top:${96 + i * 160}px"><div class="s"><span>${f}</span><span>${d}</span></div><h3 class="dos">${t}</h3><p class="dos">${r}</p></div>`).join('') + barra('noticias'),
    apagado: () => `<div class="abs" style="left:28px;bottom:60px">${logo(4)}</div><div class="abs" style="left:28px;bottom:22px">Apagado</div><div class="abs" style="right:28px;bottom:22px">0.9.19</div>`,
  };
}
