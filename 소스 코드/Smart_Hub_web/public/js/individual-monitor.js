// public/js/individual-monitor.js

document.addEventListener('DOMContentLoaded', () => {
    const realTimeDataContainer = document.getElementById('individual-data-container');
    const dailyAnalysisContainer = document.getElementById('daily-analysis-container');
    const dailySummaryTableBody = document.querySelector('#daily-summary-table tbody');
    const deviceTitle = document.getElementById('device-title');
    
    const dailyAnalysisLoadingMessage = dailyAnalysisContainer.querySelector('p');

    const urlParams = new URLSearchParams(window.location.search);
    const deviceId = urlParams.get('deviceId');

    if (deviceId) {
        deviceTitle.textContent = `${deviceId} 센서 모니터링`;
    } else {
        deviceTitle.textContent = '개별 센서 모니터링 (Device ID 없음)';
        realTimeDataContainer.innerHTML = '<p>모니터링할 Device ID를 지정해주세요. (예: /individual-monitor.html?deviceId=AC001)</p>';
        dailyAnalysisContainer.innerHTML = '';
        return;
    }

    async function fetchIndividualSensorData() {
        try {
            const response = await fetch(`/api/monitor/device/${deviceId}`);
            if (!response.ok) {
                const errorText = await response.text();
                throw new Error(`HTTP error! status: ${response.status}, message: ${errorText}`);
            }
            const data = await response.json();

            realTimeDataContainer.innerHTML = '';

            if (data.length === 0) {
                realTimeDataContainer.innerHTML = `<p>${deviceId}에 대한 실시간 센서 데이터가 없습니다.</p>`;
                return;
            }

            const ul = document.createElement('ul');
            data.forEach(sensor => {
                const li = document.createElement('li');
                
                // sensor.value를 parseFloat으로 변환 후 toFixed(2) 적용, null 처리
                const sensorValueFormatted = sensor.value !== null 
                                           ? parseFloat(sensor.value).toFixed(2) 
                                           : 'N/A';

                li.innerHTML = `
                    <strong>${sensor.sensor_type}</strong>: 
                    <span id="${sensor.device_id}_${sensor.sensor_type}_value">${sensorValueFormatted}</span>
                    <span id="${sensor.device_id}_${sensor.sensor_type}_unit">${sensor.unit}</span>
                    (최종 업데이트: <span id="${sensor.device_id}_${sensor.sensor_type}_timestamp">${new Date(sensor.timestamp).toLocaleString()}</span>)
                `;
                ul.appendChild(li);
            });
            realTimeDataContainer.appendChild(ul);

        } catch (error) {
            console.error('Error fetching individual sensor data:', error);
            realTimeDataContainer.innerHTML = '<p>실시간 데이터를 불러오는 중 오류가 발생했습니다. 서버 로그를 확인하세요.</p>';
        }
    }

    async function fetchDailyAnalysisData() {
        try {
            if (dailyAnalysisLoadingMessage) {
                dailyAnalysisLoadingMessage.style.display = 'block';
            }
            dailySummaryTableBody.innerHTML = '';
            
            const response = await fetch(`/api/device-daily-summary/${deviceId}`);
            if (!response.ok) {
                const errorText = await response.text();
                throw new Error(`HTTP error! status: ${response.status}, message: ${errorText}`);
            }
            const data = await response.json();

            if (data.length === 0) {
                dailySummaryTableBody.innerHTML = `<tr><td colspan="7">${deviceId}에 대한 일별 분석 데이터가 없습니다.</td></tr>`;
                if (dailyAnalysisLoadingMessage) {
                    dailyAnalysisLoadingMessage.style.display = 'none';
                }
                return;
            }

            data.forEach(summary => {
                const row = dailySummaryTableBody.insertRow();
                
                const unit = summary.unit || '';
                
                const minValueFormatted = summary.min_value !== null 
                                          ? parseFloat(summary.min_value).toFixed(2) + unit 
                                          : 'N/A';
                const maxValueFormatted = summary.max_value !== null 
                                          ? parseFloat(summary.max_value).toFixed(2) + unit 
                                          : 'N/A';
                const avgValueFormatted = summary.avg_value !== null 
                                          ? parseFloat(summary.avg_value).toFixed(2) + unit 
                                          : 'N/A';
                
                row.innerHTML = `
                    <td>${summary.sensor_type}</td>
                    <td>${summary.summary_date}</td>
                    <td>${minValueFormatted}</td>
                    <td>${maxValueFormatted}</td>
                    <td>${avgValueFormatted}</td>
                    <td>${summary.data_points_count}</td>
                    <td>${new Date(summary.last_updated).toLocaleString()}</td>
                `;
            });
            
            if (dailyAnalysisLoadingMessage) {
                dailyAnalysisLoadingMessage.style.display = 'none';
            }

        } catch (error) {
            console.error('Error fetching daily analysis data:', error);
            if (dailyAnalysisLoadingMessage) {
                dailyAnalysisLoadingMessage.style.display = 'block';
                dailyAnalysisLoadingMessage.textContent = '분석 데이터를 불러오는 중 오류가 발생했습니다. 서버 로그를 확인하세요.';
                dailyAnalysisLoadingMessage.style.color = 'red';
            } else {
                dailyAnalysisContainer.innerHTML = '<p style="color:red;">분석 데이터를 불러오는 중 오류가 발생했습니다. 서버 로그를 확인하세요.</p>';
            }
            dailySummaryTableBody.innerHTML = `<tr><td colspan="7">데이터 로드 실패</td></tr>`;
        }
    }

    fetchIndividualSensorData();
    fetchDailyAnalysisData();

    setInterval(fetchIndividualSensorData, 3000);
});