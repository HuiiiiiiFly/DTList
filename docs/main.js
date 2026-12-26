const themes = document.querySelectorAll('.switch button');
const widget = document.getElementById('widget');
for (const button of themes) {
  button.addEventListener('click', () => {
    for (const option of themes) option.setAttribute('aria-pressed', String(button === option));
    widget.src = 'assets/' + button.dataset.shot + '.png';
    widget.alt = button.textContent.trim() + '主题的 DT清单，四条待办，一条已完成';
  });
}

const steps = document.querySelectorAll('#instructions details');
const shot = document.getElementById('step-shot');
for (const section of steps) {
  section.addEventListener('toggle', () => {
    if (!section.open) return;
    for (const sibling of steps) if (section !== sibling) sibling.open = false;
    shot.src = 'assets/' + section.dataset.image + '.png';
    shot.alt = section.querySelector('summary').textContent + '的界面示例';
    shot.removeAttribute('width');
    shot.removeAttribute('height');
  });
}
