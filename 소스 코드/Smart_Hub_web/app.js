// app.js
const express = require('express');
const path = require('path');
const mysql = require('mysql2/promise'); // Promise 기반으로 변경
const app = express();
const port = 3000;

// public 폴더를 정적 파일 서비스용으로 설정 (모든 HTML, CSS, JS 파일이 여기 들어갑니다)
app.use(express.static(path.join(__dirname, 'public')));

// --- 데이터베이스 연결 설정 ---
const dbConfig = {
    host: '192.168.0.101', // 라즈베리파이 IP 주소
    user: 'root',
    password: '1234',
    database: 'smart_hub_db',
    dateStrings: true // 날짜/시간 데이터를 문자열로 가져오기
};

// connection 대신 pool 사용 권장 (커넥션 관리 용이)
const pool = mysql.createPool(dbConfig); // Promise 기반 pool 생성

// DB 연결 테스트 (선택 사항)
pool.getConnection()
    .then(connection => {
        console.log(`MariaDB DB에 성공적으로 연결되었습니다. ID: ${connection.threadId}`);
        connection.release(); // 연결 반환
    })
    .catch(err => {
        console.error(`MariaDB DB 연결 오류: ${err.stack}`);
        process.exit(1); // 연결 실패 시 서버 종료
    });

// --- API 엔드포인트 ---

// 1. 'device_daily_summary' 테이블 전체 데이터 API (JSON 반환)
// 전체 분석 페이지에서 사용할 수 있습니다.
app.get('/api/device-daily-summary-all', async (req, res) => {
    try {
        const [rows] = await pool.query(`SELECT * FROM device_daily_summary`);
        res.json(rows);
    } catch (err) {
        console.error(`데이터 조회 오류 (device_daily_summary): ${err.message}`);
        res.status(500).json({ error: '데이터 조회에 실패했습니다.', message: err.message });
    }
});

// 2. 'devices' 테이블 데이터 API (JSON 반환)
// 장치 선택 페이지에서 등록된 기기 목록을 가져올 때 사용합니다.
app.get('/api/devices', async (req, res) => {
    try {
        const [rows] = await pool.query(`SELECT * FROM devices`);
        res.json(rows);
    } catch (err) {
        console.error(`데이터 조회 오류 (devices): ${err.message}`);
        res.status(500).json({ error: '데이터 조회에 실패했습니다.', message: err.message });
    }
});

// 3. 특정 장치의 'device_daily_summary' 데이터 API (JSON 반환)
// 장치 분석 페이지에서 특정 device_id의 데이터를 가져올 때 사용합니다.
app.get('/api/device-daily-summary/:device_id', async (req, res) => {
    const deviceId = req.params.device_id;
    try {
        const [rows] = await pool.query(`SELECT * FROM device_daily_summary WHERE device_id = ?`, [deviceId]);
        res.json(rows);
    } catch (err) {
        console.error(`데이터 조회 오류 (device_daily_summary, device_id: ${deviceId}): ${err.message}`);
        res.status(500).json({ error: '데이터 조회에 실패했습니다.', message: err.message });
    }
});


// --- 실시간 모니터링 API 엔드포인트 추가 ---

// 4. 전체 센서 데이터 API (모든 디바이스의 최신 센서 값)
// /overallMonitor.html 페이지에서 사용할 것입니다.
app.get('/api/monitor/overall', async (req, res) => {
    try {
        const [rows] = await pool.query(`
            SELECT
                d.device_id,
                d.device_name,
                sr.sensor_type,
                sr.value,
                sr.unit,
                sr.timestamp
            FROM
                devices d
            LEFT JOIN (
                SELECT
                    device_id,
                    sensor_type,
                    value,
                    unit,
                    timestamp,
                    ROW_NUMBER() OVER(PARTITION BY device_id, sensor_type ORDER BY timestamp DESC) as rn
                FROM
                    sensor_readings
            ) AS sr ON d.device_id = sr.device_id AND sr.rn = 1
            ORDER BY d.device_id, sr.sensor_type;
        `);

        // 데이터를 device별로 그룹화하여 클라이언트에 편리하게 전달
        const aggregatedData = {};
        rows.forEach(row => {
            if (!aggregatedData[row.device_id]) {
                aggregatedData[row.device_id] = {
                    device_name: row.device_name,
                    location: row.location,
                    sensors: {}
                };
            }
            if (row.sensor_type) {
                aggregatedData[row.device_id].sensors[row.sensor_type] = {
                    value: row.value,
                    unit: row.unit,
                    timestamp: row.timestamp
                };
            }
        });

        res.json(aggregatedData);
    } catch (error) {
        console.error('Error fetching overall monitor data:', error);
        res.status(500).json({ error: 'Failed to fetch overall monitor data' });
    }
});

// 5. 개별 센서 데이터 API (특정 device_id의 모든 sensor_type 최신 값)
// /individualMonitor.html 페이지에서 사용할 것입니다.
app.get('/api/monitor/device/:deviceId', async (req, res) => {
    const deviceId = req.params.deviceId;
    try {
        const [rows] = await pool.query(`
            SELECT
                sr.device_id,
                sr.sensor_type,
                sr.value,
                sr.unit,
                sr.timestamp
            FROM
                sensor_readings sr
            JOIN (
                SELECT
                    device_id,
                    sensor_type,
                    MAX(timestamp) AS max_timestamp
                FROM
                    sensor_readings
                WHERE
                    device_id = ?
                GROUP BY
                    device_id, sensor_type
            ) AS latest_readings
            ON sr.device_id = latest_readings.device_id
            AND sr.sensor_type = latest_readings.sensor_type
            AND sr.timestamp = latest_readings.max_timestamp
            WHERE sr.device_id = ?
        `, [deviceId, deviceId]);

        res.json(rows);
    } catch (error) {
        console.error(`Error fetching individual monitor data for device: ${deviceId}`, error);
        res.status(500).json({ error: 'Failed to fetch individual monitor data' });
    }
});


// --- 서버 시작 ---
app.listen(port, () => {
    console.log(`Express 서버가 http://localhost:${port} 에서 실행 중입니다.`);
    console.log(`메인 페이지: http://localhost:${port}/index.html`);
    console.log(`전체 모니터링: http://localhost:${port}/overall-monitor.html`);
    console.log(`개별 모니터링 예시: http://localhost:${port}/individual-monitor.html?deviceId=AC001`);
});

// 서버 종료 시 DB 연결 풀도 종료
process.on('SIGINT', async () => {
    console.log('서버 종료 요청 받음. DB 연결 풀 종료 중...');
    try {
        await pool.end(); // 풀의 모든 연결 종료
        console.log('MariaDB DB 연결 풀이 종료되었습니다.');
        process.exit(0);
    } catch (err) {
        console.error(`MariaDB DB 연결 종료 오류: ${err.message}`);
        process.exit(1);
    }
});