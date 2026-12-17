import {t} from '../localization.js';

export const cards=['digitalCard','analogSquare','analogClassic','analogMinimal','cityCard'];
const styles={
  clock:['welfare','mond','insideDream','simple','largeDate',...cards],
  calendar:['spacious','split','todo','island','tile','grid','countdown','remaining'],
  weather:['1','2','3','4'],performance:['1','2','3'],pomodoro:['1','2'],countdown:['1','2','3'],
  moments:['1','2'],spectrum:['pulse','blocks','waves'],
};
export function styleChoices(scope){
  const labels={
    clock:[...Array(5),t('数字卡片','Digital'),t('方形表盘','Square'),t('经典表盘','Classic'),t('极简表盘','Minimal'),t('城市时钟','City')],
    calendar:[t('月历','Month'),t('分栏月历','Split'),t('日历与待办','Tasks'),t('紧凑日历','Compact'),t('日期卡片','Tile'),t('月历卡片','Grid'),t('倒数日','Countdown'),t('剩余时间','Remaining')],
    spectrum:[t('脉冲','Pulse'),t('方块','Blocks'),t('波浪','Waves')],
  }[scope]||[];
  return styles[scope].map((id,i)=>[id,labels[i]||t(`样式 ${i+1}`,`Style ${i+1}`)]);
}
export const hasStyle=(scope,value)=>styles[scope]?.includes(value)??false;
export function baseWidth({kind,theme,style}){
  if(kind==='clock'&&cards.includes(style))return 190;
  if(kind==='calendar')return theme==='todo'?820:['tile','grid','countdown','remaining'].includes(theme)?190:400;
  if(['performance','countdown','pomodoro','moments'].includes(kind)&&String(style)!=='1')return 190;
  return 400;
}
