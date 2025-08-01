// public/js/overall-monitor.js

document.addEventListener('DOMContentLoaded', () => {
    const dataContainer = document.getElementById('overall-data-container');

    async function fetchOverallSensorData() {
        try {
            const response = await fetch('/api/monitor/overall');
            if (!response.ok) {
                throw new Error(`HTTP error! status: ${response.status}`);
            }
            const data = await response.json();
            
            dataContainer.innerHTML = '';

            if (Object.keys(data).length === 0) {
                dataContainer.innerHTML = '<p>등록된 디바이스 또는 센서 데이터가 없습니다.</p>';
                return;
            }

            // data가 객체 형태이므로 for...in 루프를 유지합니다.
            for (const deviceId in data) { // deviceId는 'AC001', 'AC002'와 같은 문자열 키입니다.
                const device = data[deviceId]; // device는 해당 키에 해당하는 객체입니다.
                const deviceCard = document.createElement('div');
                deviceCard.className = 'device-card';
                
                let sensorsHtml = '<ul>';
                for (const sensorType in device.sensors) {
                    const sensor = device.sensors[sensorType];

                    const sensorValueFormatted = sensor.value !== null 
                                                   ? parseFloat(sensor.value).toFixed(2) 
                                                   : 'N/A';

                    sensorsHtml += `
                        <li>
                            <strong>${sensorType}</strong>:
                            <span id="${deviceId}_${sensorType}_value">${sensorValueFormatted}</span>
                            <span id="${deviceId}_${sensorType}_unit">${sensor.unit || ''}</span>
                            (최종 업데이트: <span id="${deviceId}_${sensorType}_timestamp">${new Date(sensor.timestamp).toLocaleString()}</span>)
                        </li>
                    `;
                }
                sensorsHtml += '</ul>';

                deviceCard.innerHTML = `
                    <h2>${deviceId} (${device.device_name || '이름 없음'})</h2> <p>위치: ${device.location || '위치 정보 없음'}</p>
                    ${sensorsHtml}
                    <div class="detail-button-container">
                        <button class="detail-button" onclick="location.href='/individual-monitor.html?deviceId=${deviceId}'">자세히 보기</button> </div>
                `;
                dataContainer.appendChild(deviceCard);
            }
        } catch (error) {
            console.error('Error fetching overall sensor data:', error);
            dataContainer.innerHTML = '<p>데이터를 불러오는 중 오류가 발생했습니다.</p>';
        }
    }

    fetchOverallSensorData();
    setInterval(fetchOverallSensorData, 5000);
});