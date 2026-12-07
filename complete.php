<?php
require __DIR__.'/../config.php';
function reply_text(string $s):never {no_cache();header('Content-Type: text/plain');header('Content-Length: '.strlen($s));exit($s);}
function integer_range(array $d,string $k,int $lo,int $hi):bool {return isset($d[$k])&&is_int($d[$k])&&$d[$k]>=$lo&&$d[$k]<=$hi;}
function identity($v):bool{return is_string($v)&&preg_match('/^[a-zA-Z0-9_-]{1,64}$/D',$v);}
$deviceRequest=($_GET['device']??'')==='1';
if($deviceRequest){
 $key=@file_get_contents(PRIVATE_DIR.'/complete-device-key.txt');$got=$_SERVER['HTTP_X_API_KEY']??null;
 if($key===false||!preg_match('/^[a-f0-9]{64}$/D',trim($key)))reject_device(503,'DEVICE KEY NOT CONFIGURED');
 if(!is_string($got)||!hash_equals(trim($key),$got))reject_device(403,'DENIED');
 if($_SERVER['REQUEST_METHOD']!=='POST')reject_device(405,'METHOD');
 if(strtolower(trim(explode(';',$_SERVER['CONTENT_TYPE']??'')[0]))!=='application/json')reject_device(415,'JSON REQUIRED');
 $raw=file_get_contents('php://input',false,null,0,4097);if($raw===false||strlen($raw)>4096)reject_device(413,'TOO LARGE');
 try{$d=json_decode($raw,true,32,JSON_THROW_ON_ERROR);}catch(JsonException $e){reject_device(400,'BAD JSON');}
 if(!is_array($d)||array_is_list($d)||!identity($d['device']??null)||($d['source']??'')!=='actual_sensors')reject_device(400,'BAD DEVICE');
 $unit=$d['device'];$pdo=db();
 if(($d['kind']??'')==='event'){
  if(!is_string($d['event_id']??null)||!preg_match('/^[a-z0-9-]{1,80}$/D',$d['event_id']))reject_device(400,'BAD EVENT');
  foreach(['seq'=>[0,4294967295],'uptime_ms'=>[0,4294967295],'command_id'=>[0,4294967295],'weight_dg'=>[-150000,150000], 'before_dg'=>[-150000,150000],'after_dg'=>[-150000,150000], 'distance_mm'=>[-1,8190], 'type'=>[1,14],'mode'=>[0,2],'valid'=>[0,3],'state'=>[0,4],'spill'=>[0,1],'pump'=>[0,1],'after_valid'=>[0,1],'rgb'=>[0,7],'buzzer'=>[0,1],'gateway_received_utc'=>[0,4294967295]] as $k=>$r)if(!integer_range($d,$k,...$r))reject_device(400,'BAD EVENT FIELD');
  $pdo->beginTransaction();
  // Serialize against heartbeat/commands for this single-device installation.
  $pdo->query('SELECT id FROM complete_state WHERE id=1 FOR UPDATE')->fetch();
  $q=$pdo->prepare('INSERT IGNORE INTO complete_events(device,event_id,seq,type,mode,valid,weight_dg,distance_mm,gateway_received_utc,payload) VALUES(?,?,?,?,?,?,?,?,?,?)');
  $q->execute([$unit,$d['event_id'],$d['seq'],$d['type'],$d['mode'],$d['valid'],($d['valid']&2)?$d['weight_dg']:null,($d['valid']&1)?$d['distance_mm']:null,$d['gateway_received_utc']?:null,json_encode($d)]);
  if(!$q->rowCount()){
   $existing=$pdo->prepare('SELECT payload FROM complete_events WHERE device=? AND event_id=?');$existing->execute([$unit,$d['event_id']]);$old=json_decode($existing->fetchColumn(),true);
   $compare=$d;unset($old['gateway_received_utc'],$compare['gateway_received_utc']);
   if($old!=$compare){$pdo->rollBack();reject_device(409,'EVENT ID COLLISION: CHECK EVENT_EPOCH');}
  }else{
   if($d['command_id']&&in_array($d['type'],[5,6,10],true)){
    $status=$d['type']===5?'running':([0=>'unknown',1=>'running',2=>'completed',3=>'rejected',4=>'interrupted'][$d['state']]);
    $pdo->prepare("INSERT INTO complete_commands(device,id,action,status,before_dg,after_dg) VALUES(?,?,?,?,?,?) ON DUPLICATE KEY UPDATE status=IF(status IN ('completed','interrupted','rejected') AND VALUES(status)='running',status,VALUES(status)),before_dg=VALUES(before_dg),after_dg=COALESCE(VALUES(after_dg),after_dg),updated_at=NOW()")
      ->execute([$unit,$d['command_id'],($d['command_id']%2)?'D':'A',$status,$d['before_dg'],$d['after_valid']?$d['after_dg']:null]);
   }
   if($d['type']===9&&$d['mode']===0)$pdo->prepare('INSERT IGNORE INTO complete_sleep(device,start_event_id,start_utc) VALUES(?,?,?)')->execute([$unit,$d['event_id'],$d['gateway_received_utc']?:null]);
   if($d['type']===1)$pdo->prepare('UPDATE complete_sleep SET end_event_id=? WHERE device=? AND end_event_id IS NULL')->execute([$d['event_id'],$unit]);
   if($d['type']===11)$pdo->prepare('UPDATE complete_sleep SET end_event_id=?,end_utc=? WHERE device=? AND end_event_id IS NULL')->execute([$d['event_id'],$d['gateway_received_utc']?:null,$unit]);
  }
  $pdo->commit();reply_text('ACK:'.$d['event_id']);
 }
 if(($d['kind']??'')!=='state'||!identity($d['boot']??null))reject_device(400,'BAD STATE');
 foreach(['id'=>[0,4294967294],'reading_dg'=>[-150000,150000],'before_dg'=>[-150000,150000],'after_dg'=>[-150000,150000],'after_valid'=>[0,1],'state'=>[0,4],'distance_mm'=>[-1,8190],'pump'=>[0,1],'spill'=>[0,1],'storage_ok'=>[0,1],'valid'=>[0,3],'mode'=>[0,2],'mcu_queue'=>[0,24],'dropped'=>[0,4294967295],'fs_free'=>[0,16777216],'queued'=>[0,1000000],'failed_writes'=>[0,4294967295],'rgb'=>[0,7],'buzzer'=>[0,1],'debug'=>[0,1],'rssi'=>[-200,0],'heap'=>[0,1000000],'flash_bytes'=>[0,16777216],'last_http'=>[-1000,599]] as $k=>$r)if(!integer_range($d,$k,...$r))reject_device(400,'BAD STATE FIELD');
 foreach(['serial_fresh','sleep_confirmed','fs_ok'] as $k)if(!is_bool($d[$k]??null))reject_device(400,'BAD FLAG');
 $pdo->beginTransaction();$row=$pdo->query('SELECT * FROM complete_state WHERE id=1 FOR UPDATE')->fetch();$prior=json_decode($row['payload'],true)?:[];
 if(($prior['boot']??'')!==$d['boot'])$pdo->prepare("UPDATE complete_commands SET status='cancelled_restart',updated_at=NOW() WHERE device=? AND status='pending'")->execute([$unit]);
 $pdo->prepare('UPDATE complete_state SET seen_at=?,payload=? WHERE id=1')->execute([time(),json_encode($d)]);
 if($d['serial_fresh']&&$d['id']){
  $status=[0=>'unknown',1=>'running',2=>'completed',3=>'rejected',4=>'interrupted'][$d['state']];
  $pdo->prepare("UPDATE complete_commands SET status=?,before_dg=?,after_dg=?,updated_at=NOW() WHERE device=? AND id=? AND status IN ('pending','running','unknown')")->execute([$status,$d['before_dg'],$d['after_valid']?$d['after_dg']:null,$unit,$d['id']]);
  $pdo->prepare("UPDATE complete_commands SET status='superseded',updated_at=NOW() WHERE device=? AND id<? AND status='pending'")->execute([$unit,$d['id']]);
 }
 $pdo->exec("UPDATE complete_commands SET status='expired' WHERE status='pending' AND created_at<NOW()-INTERVAL 15 SECOND");
 $q=$pdo->prepare("SELECT id,action FROM complete_commands WHERE device=? AND status='pending' ORDER BY (action='O') DESC,id LIMIT 1");$q->execute([$unit]);$c=$q->fetch();
 if($c&&$c['action']!=='W'&&(!$d['serial_fresh']||$d['mode']===0))$c=false;
 if($c&&$c['action']==='D'&&($d['valid']!==3||$d['spill']||$d['reading_dg']<2000||!$d['fs_ok']||!$d['storage_ok']||$d['mcu_queue']>20))$c=false;
 $pdo->commit();reply_text($c?'C,'.$c['id'].','.$c['action']:'NONE');
}
browser_session();if(empty($_SESSION['ok']))json_out(['error'=>'login'],401);
if(!in_array($_SERVER['REQUEST_METHOD'],['GET','POST'],true))json_out(['error'=>'method'],405);
$pdo=db();
if($_SERVER['REQUEST_METHOD']==='POST'){
 if(!csrf_valid($_POST['csrf']??null))json_out(['error'=>'Reload page: invalid request token'],403);
 $action=$_POST['action']??'';if(!is_string($action)||!in_array($action,str_split('DUMSWROBQ'),true))json_out(['error'=>'Unknown command'],400);
 $pdo->beginTransaction();$row=$pdo->query('SELECT * FROM complete_state WHERE id=1 FOR UPDATE')->fetch();$s=json_decode($row['payload'],true)?:[];
 $unit=$s['device']??'';$error='';
 if(!identity($unit)||time()-(int)$row['seen_at']>15)$error='Gateway offline';
 elseif($action!=='W'&&(empty($s['serial_fresh'])||($s['mode']??0)===0))$error='Wake Arduino first';
 elseif($action==='B'&&($s['mode']??0)!==2)$error='Maintenance mode required';
 elseif($action==='D'&&($_POST['ready']??'')!=='1')$error='Confirm operator readiness';
 elseif($action==='D'&&(($s['valid']??0)!==3||!empty($s['spill'])||($s['reading_dg']??0)<2000||empty($s['storage_ok'])||empty($s['fs_ok'])||($s['fs_free']??0)<8192||($s['mcu_queue']??24)>20))$error='Pump blocked: check sensors, liquid, spill and log storage';
 $q=$pdo->prepare("SELECT COUNT(*) FROM complete_commands WHERE device=? AND status='pending' AND created_at>=NOW()-INTERVAL 15 SECOND");$q->execute([$unit]);if($q->fetchColumn()&&$action!=='O')$error='Wait for the pending command';
 if($error){$pdo->rollBack();json_out(['error'=>$error],409);}
 if($action==='O')$pdo->prepare("UPDATE complete_commands SET status='cancelled_stop' WHERE device=? AND status='pending'")->execute([$unit]);
 $q=$pdo->prepare('SELECT COALESCE(MAX(id),0) FROM complete_commands WHERE device=?');$q->execute([$unit]);$id=max((int)$q->fetchColumn(),(int)($s['id']??0))+1;if(($id%2)===0)$id++;
 if($id>4294967294){$pdo->rollBack();json_out(['error'=>'Command ID exhausted'],409);}
 $pdo->prepare('INSERT INTO complete_commands(device,id,action) VALUES(?,?,?)')->execute([$unit,$id,$action]);$pdo->commit();json_out(['message'=>'Queued command #'.$id]);
}
$row=$pdo->query('SELECT * FROM complete_state WHERE id=1')->fetch();$s=json_decode($row['payload'],true)?:[];
$unit=$s['device']??'';
if(($_GET['export']??'')==='events'){
 no_cache();header('Content-Type: text/csv; charset=UTF-8');header('Content-Disposition: attachment; filename="sensitizer-events.csv"');$out=fopen('php://output','w');
 fputcsv($out,['device','event_id','seq','type','mode','valid','weight_g','distance_mm','gateway_received_utc','server_received_at','payload']);
 $q=$pdo->prepare('SELECT * FROM complete_events WHERE device=? ORDER BY server_received_at,event_id');$q->execute([$unit]);while($e=$q->fetch())fputcsv($out,[$e['device'],$e['event_id'],$e['seq'],$e['type'],$e['mode'],$e['valid'],$e['weight_dg']===null?'':$e['weight_dg']/10,$e['distance_mm'],$e['gateway_received_utc'],$e['server_received_at'],$e['payload']]);exit;
}
$q=$pdo->prepare('SELECT * FROM complete_commands WHERE device=? ORDER BY id DESC LIMIT 30');$q->execute([$unit]);$commands=$q->fetchAll();
$q=$pdo->prepare('SELECT * FROM complete_events WHERE device=? ORDER BY server_received_at DESC,event_id DESC LIMIT 30');$q->execute([$unit]);$events=$q->fetchAll();
$q=$pdo->prepare('SELECT *,IF(start_utc IS NOT NULL AND end_utc>=start_utc,end_utc-start_utc,NULL) AS duration_s FROM complete_sleep WHERE device=? ORDER BY start_utc DESC LIMIT 20');$q->execute([$unit]);$sleep=$q->fetchAll();
json_out(['online'=>time()-(int)$row['seen_at']<=15,'state'=>$s,'commands'=>$commands,'events'=>$events,'sleep'=>$sleep]);
