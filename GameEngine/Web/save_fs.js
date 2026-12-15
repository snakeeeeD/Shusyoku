// ブラウザ版：セーブ・設定を IndexedDB（ブラウザの保存場所）に残す（tools/web_build.py が --pre-js で入れる）
//   /save を IndexedDB とつなぎ、ゲームが始まる前に中身を読んでおく（読み終わるまで main を待たせる）
//   書いた後は、C++ の SaveStore::Flush が IndexedDB へ写す
Module.preRun = Module.preRun || [];
Module.preRun.push(function () {
  FS.mkdir('/save');
  FS.mount(IDBFS, {}, '/save');
  addRunDependency('save');
  FS.syncfs(true, function (err) {
    if (err) console.error('save: ' + err);
    removeRunDependency('save');
  });
  // 「このサイトの保存は、容量が足りなくても消さないで」とブラウザに頼む（認めるかはブラウザが決める。待たない）
  if (navigator.storage && navigator.storage.persist) navigator.storage.persist();
});
