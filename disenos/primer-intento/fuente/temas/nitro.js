{
  const cab = (t, m) => `<div class="campo cab"><span class="n">${t}</span>${bat()}<span class="m">${m}</span></div>`;
  TEMAS.nitro = {
    inicio: () => `<div class="campo" style="height:300px"><div class="canto" style="left:14px;top:286px">${logo(6, 'neg')}</div>
      <div class="hora"><span>${HORA.slice(0, 2)}</span><span>${HORA.slice(3)}</span></div><div class="abs" style="right:16px;top:14px">${bat()}</div>
      <div class="lado">${ico('cielo', 60, 4)}<div class="gr">${GRADOS}</div><p>${CIELO}</p><p style="margin-top:14px">Miércoles<br>23 dic 2026</p></div></div>
      <div class="tit" style="top:309px">Recordatorios<span>${RECUERDA.length}</span></div>
      <ul class="rec">${RECUERDA.map(([t, c, v]) => `<li class="${v ? 'v' : ''}"><span class="uno">${t}</span>${c ? `<em>${c}</em>` : ''}</li>`).join('')}</ul>
      <div class="apps">${APPS.map((a, i) => `<div class="${i ? '' : 'sel'}">${ico(a, 34, 3)}${a}</div>`).join('')}</div><div class="pie">${SINC}</div>`,
    compra: () => cab('Lista de la compra', '4/6') + COMPRA.map(([t, h, c], i) => `${c ? `<div class="cur" style="top:${94 + i * 64}px;height:61px"></div>` : ''}<div class="fila ${h ? 'h' : ''}" style="top:${94 + i * 64}px"><span class="c">${h ? visto(22, 5) : ''}</span><span class="t">${t}</span></div>`).join('') + barra('compra'),
    enfoque: () => `<div class="nivel" style="height:${Math.round(800 * QUEDAN / BLOQUE)}px"></div><div class="dif"><div class="pest"><b><span>Enfoque</span></b><span>Descanso</span><span>Descanso largo</span></div>
      <div class="num deco">${QUEDAN}</div><div class="hasta">hasta las 22:50</div><div class="van"><u class="a"></u><u></u><u></u><u></u><span>0 de 4 hasta el descanso largo</span></div></div>` + barra('enfoque'),
    calendario: () => cab(MES, ANO) + `<div class="rej">${DIAS.map(d => `<div class="w">${d}</div>`).join('')}${SEMANAS.flat().map((d, i) => `<div class="${d === HOY ? 'hoy' : ''} ${i % 7 > 4 ? 'f' : ''}">${d || ''}${COSAS[d] ? `<span class="p">${'<u></u>'.repeat(Math.min(3, COSAS[d]))}</span>` : ''}</div>`).join('')}</div>
      <div class="dia">Hoy, miércoles 30<span>4</span></div>` + AGENDA.map(([, q, l, a, b], i) => `<div class="ev" style="top:${430 + i * 76}px"><span class="h ${i ? '' : 'l'}">${i ? a : 'Todo<br>el día'}</span><span class="q"><span class="uno" style="display:block">${q}</span>${l || b ? `<em>${[b && (i ? 'hasta las ' + b : b), l].filter(Boolean).join(' · ')}</em>` : ''}</span></div>`).join('') + barra('calendario'),
    noticias: () => cab('Noticias', '5/6') + `<div class="cur" style="top:94px;height:157px"></div>` + NOTICIAS.map(([f, d, t, r], i) => `<div class="no" style="top:${94 + i * 160}px;${i === 3 ? 'border:0' : ''}"><div class="s">${f ? `<b>${f}</b>` : '<b>&nbsp;</b>'}<span>${d}</span></div><h3 class="dos">${t}</h3><p class="dos">${r}</p></div>`).join('') + barra('noticias'),
    apagado: () => `<div class="canto deco" style="left:78px;top:763px">${logo(18, 'neg')}</div><div class="fin">Apagado<br>0.9.19</div>`,
  };
}
