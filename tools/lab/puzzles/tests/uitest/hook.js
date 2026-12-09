  window.civUI = (pz, ans) => {
    st.pz = pz; st.g = buildGeo(pz); st.view = 'mine'; st.variant = 1; st.answers = {};
    const res = [];
    for (const [name, v] of [['v1', ans], ['v2', ans.alt]]) {
      if (!v) continue;
      st.plan = JSON.parse(JSON.stringify(v.actions || []));
      const r = turnSummary(), m = r.mine, a = r.ai;
      res.push(name + ': city ' + (r.city ? (m.captured ? 'TAKEN' : '-' + m.cityDmg) : '-') + ' kills ' + m.killed + ' lost ' + m.lost + ' risk ' + m.risk + ' dmg ' + (m.unitDmg + m.allCityDmg));
      if (name === 'v1') res.push('AI: city ' + (r.city ? (a.captured ? 'TAKEN' : '-' + a.cityDmg) : '-') + ' kills ' + a.killed + ' lost ' + a.lost + ' dmg ' + ((a.unitDmg || 0) + (a.allCityDmg || 0)));
    }
    return res;
  };
