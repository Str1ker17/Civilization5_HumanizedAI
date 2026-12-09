
(function () {
  const st = { data: null, keep: {}, db: null, byId: {} };
  const el = id => document.getElementById(id);
  const esc = s => String(s == null ? '' : s).replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
  const linkIds = s => esc(s).replace(/\b([PEWT]\d{1,3})\b/g, (m, id) => st.byId[id] ? '<a href="#r-' + id + '" data-jump="' + id + '">' + id + '</a>' : m);

  function counts(rules) {
    let warn = 0, kept = 0;
    for (const r of rules) { if (r.status !== 'measured') warn++; if (st.keep[r.key]) kept++; }
    return { total: rules.length, warn, kept };
  }

  function renderSummary() {
    const box = el('summary'); box.textContent = '';
    const links = el('chapLinks'); links.textContent = '';
    for (const ch of st.data.chapters) {
      const c = counts(ch.rules);
      const d = document.createElement('div'); d.className = 'sum';
      d.innerHTML = '<span class="nm">' + esc(ch.name) + '</span><span class="nums"><strong>' + c.total + '</strong> правил, <strong>' + c.warn + '</strong> не проверено, <strong>' + c.kept + '</strong> оставить</span>';
      box.appendChild(d);
      const a = document.createElement('a'); a.href = '#ch-' + ch.id;
      a.innerHTML = '<b>' + esc(ch.id) + '</b>' + esc(ch.short || ch.name) + ' <small>' + c.kept + '/' + c.total + '</small>';
      links.appendChild(a);
    }
  }

  function visible(r) {
    if (el('fWarn').checked && r.status === 'measured') return false;
    if (el('fOpen').checked && st.keep[r.key]) return false;
    const q = el('fText').value.trim().toLowerCase();
    if (q) {
      const hay = [r.id, r.title, r.rule, r.code, r.option, r.source, r.impact, r.section].join(' ').toLowerCase();
      if (!hay.includes(q)) return false;
    }
    return true;
  }

  function rowHtml(r) {
    const warn = r.status !== 'measured';
    const chips = (r.status === 'planned' ? '<span class="chip plan">в планах</span>' : '') + (r.option ? '<span class="chip opt">' + esc(String(r.option).replace('GAMEOPTION_HUMANIZED_', '')) + '</span>' : '');
    const imp = r.impact || 'не измерено';
    return '<div class="row' + (warn ? ' warn' : '') + '" id="r-' + esc(r.id) + '">' +
      '<div class="id">' + esc(r.id) + '</div>' +
      '<div><div class="ttl">' + esc(r.title) + chips + '</div><div class="txt">' + linkIds(r.rule) + '</div></div>' +
      '<div class="code"><span class="lbl">Код</span>' + esc(r.code) + (r.option ? '<br>' + esc(r.option) : '') + '</div>' +
      '<div class="src"><span class="lbl">Откуда</span>' + esc(r.source) + '</div>' +
      '<div class="imp' + (/^не измерено/.test(imp) ? ' none' : '') + '"><span class="lbl">Импакт</span>' + esc(imp) + '</div>' +
      '<div class="keep"><input type="checkbox" id="k-' + esc(r.key) + '" data-key="' + esc(r.key) + '" aria-label="Оставить ' + esc(r.id) + '"' + (st.keep[r.key] ? ' checked' : '') + (st.db ? '' : ' disabled') + '></div>' +
      '</div>';
  }

  function renderMain() {
    const main = el('main'); const parts = [];
    for (const ch of st.data.chapters) {
      parts.push('<section class="chapter"><h2 id="ch-' + esc(ch.id) + '">' + esc(ch.title) + ' <code>' + esc(ch.name) + '</code></h2><p class="about">' + linkIds(ch.about) + '</p>');
      const groups = [];
      for (const r of ch.rules) {
        let g = groups.find(x => x.name === r.section);
        if (!g) { g = { name: r.section, rules: [] }; groups.push(g); }
        g.rules.push(r);
      }
      let shown = 0;
      for (const g of groups) {
        const rs = g.rules.filter(visible);
        if (!rs.length) continue;
        shown += rs.length;
        parts.push('<h3>' + esc(g.name) + '</h3><div class="rules"><div class="row head"><div>№</div><div>Правило</div><div>Код</div><div>Откуда</div><div>Импакт</div><div>Оставить</div></div>' + rs.map(rowHtml).join('') + '</div>');
      }
      if (!shown) parts.push('<div class="rules"><p class="empty">Под фильтр ничего не попало.</p></div>');
      parts.push('</section>');
    }
    main.innerHTML = parts.join('');
  }

  function renderIssues() {
    const box = el('issues');
    const list = st.data.issues || [];
    if (!list.length) { box.hidden = true; return; }
    const names = { open: 'нужно решение', bug: 'похоже на ошибку', order: 'решено порядком', note: 'заметка' };
    box.hidden = false;
    box.innerHTML = '<h2>Противоречия и странности</h2><p class="about">Где два правила требуют разного. «Решено порядком» значит, что код выбирает одно, и у правила стоит «за исключением». Остальное ждёт твоего решения.</p><ol class="iss">' +
      list.map(i => '<li class="' + esc(i.state) + '"><span class="st">' + esc(names[i.state] || i.state) + '</span> ' + linkIds(i.text) + '</li>').join('') + '</ol>';
  }

  function render() { renderSummary(); renderIssues(); renderMain(); }

  document.addEventListener('click', e => {
    const a = e.target.closest('a[data-jump]');
    if (!a) return;
    const row = el('r-' + a.dataset.jump);
    if (!row) return;
    document.querySelectorAll('.row.target').forEach(x => x.classList.remove('target'));
    row.classList.add('target');
  });
  document.addEventListener('change', async e => {
    const box = e.target.closest('input[data-key]');
    if (!box || !st.db) return;
    const key = box.dataset.key; const val = box.checked;
    st.keep[key] = val;
    renderSummary();
    try { await st.db.doc('review/' + key).set({ keep: val, at: Date.now() }); el('status').textContent = 'Сохранено.'; }
    catch (err) { box.checked = !val; st.keep[key] = !val; renderSummary(); el('status').textContent = 'Не сохранилось: нет прав на запись или нет связи. Попробуй ещё раз.'; }
  });
  ['fWarn', 'fOpen'].forEach(id => el(id).addEventListener('change', renderMain));
  el('fText').addEventListener('input', renderMain);

  async function connectDb() {
    if (!window.claude || !window.claude.use) { el('status').textContent = 'Отметки сохраняются только на claude.ai.'; return; }
    const db = await window.claude.use('db');
    if (!db) { el('status').textContent = 'Хранилище отметок недоступно, войди в claude.ai.'; return; }
    st.db = db;
    let ready = false;
    const timer = setTimeout(() => { if (!ready) el('status').textContent = 'Отметки пока не загрузились.'; }, 10000);
    db.collection('review').onSnapshot(snap => {
      ready = true; clearTimeout(timer);
      const next = {};
      for (const d of snap.docs) { const v = d.data(); if (v && v.keep) next[d.id] = true; }
      st.keep = next;
      el('status').textContent = 'Отметки загружены.';
      if (st.data) render();
    }, () => { clearTimeout(timer); el('status').textContent = 'Отметки недоступны.'; });
    if (st.data) renderMain();
  }

  fetch('rules.json').then(r => r.json()).then(data => {
    st.data = data;
    for (const ch of data.chapters) for (const r of ch.rules) st.byId[r.id] = r;
    el('foot').textContent = data.note || '';
    render();
    if (location.hash) { const t = document.querySelector(location.hash.replace(/[^#\w-]/g, '')); if (t) t.scrollIntoView(); }
  }).catch(() => { el('main').innerHTML = '<p class="empty">Не удалось загрузить список правил. Обнови страницу.</p>'; });
  connectDb();
})();
