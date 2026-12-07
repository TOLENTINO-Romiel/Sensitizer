USE sensitizer;
CREATE TABLE IF NOT EXISTS complete_state(id TINYINT PRIMARY KEY,seen_at BIGINT NOT NULL,payload MEDIUMTEXT NOT NULL) ENGINE=InnoDB;
INSERT IGNORE INTO complete_state VALUES(1,0,'{}');
CREATE TABLE IF NOT EXISTS complete_commands(
 device VARCHAR(64) NOT NULL,id INT UNSIGNED NOT NULL,action CHAR(1) NOT NULL,status VARCHAR(24) NOT NULL DEFAULT 'pending',
 before_dg INT NULL,after_dg INT NULL,created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,updated_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
 PRIMARY KEY(device,id),INDEX(status,created_at)
) ENGINE=InnoDB;
CREATE TABLE IF NOT EXISTS complete_events(
 device VARCHAR(64) NOT NULL,event_id VARCHAR(80) NOT NULL,seq INT UNSIGNED NOT NULL,type TINYINT UNSIGNED NOT NULL,
 mode TINYINT UNSIGNED NOT NULL,valid TINYINT UNSIGNED NOT NULL,weight_dg INT NULL,distance_mm INT NULL,
 gateway_received_utc BIGINT NULL,server_received_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,payload MEDIUMTEXT NOT NULL,
 PRIMARY KEY(device,event_id),INDEX(device,seq),INDEX(server_received_at)
) ENGINE=InnoDB;
CREATE TABLE IF NOT EXISTS complete_sleep(
 device VARCHAR(64) NOT NULL,start_event_id VARCHAR(80) NOT NULL,end_event_id VARCHAR(80) NULL,start_utc BIGINT NULL,end_utc BIGINT NULL,
 PRIMARY KEY(device,start_event_id)
) ENGINE=InnoDB;
GRANT SELECT,INSERT,UPDATE ON sensitizer.complete_state TO 'sensitizer_app'@'localhost';
GRANT SELECT,INSERT,UPDATE ON sensitizer.complete_commands TO 'sensitizer_app'@'localhost';
GRANT SELECT,INSERT,UPDATE ON sensitizer.complete_events TO 'sensitizer_app'@'localhost';
GRANT SELECT,INSERT,UPDATE ON sensitizer.complete_sleep TO 'sensitizer_app'@'localhost';
