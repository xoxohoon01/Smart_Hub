// public/js/overall-analysis.js

document.addEventListener('DOMContentLoaded', async () => {
    const loadingMessage = document.getElementById('loading-message');
    const tableBody = document.getElementById('table-body');

    async function fetchOverallAnalysisData() {
        try {
            loadingMessage.style.display = 'block';
            tableBody.innerHTML = '';

            const response = await fetch('/api/device-daily-summary-all');
            if (!response.ok) {
                const errorText = await response.text();
                throw new Error(`HTTP error! status: ${response.status}, message: ${errorText}`);
            }
            const data = await response.json();

            if (data.length === 0) {
                // 컬럼 수가 8개이므로 colspan을 8로 변경
                tableBody.innerHTML = '<tr><td colspan="8">데이터가 없습니다.</td></tr>';
                loadingMessage.textContent = '데이터가 없습니다.';
                return;
            }

            data.forEach(summary => {
                const row = tableBody.insertRow();
                
                // 값들을 숫자로 변환 후 toFixed(2) 적용, null 처리 및 단위 추가
                const unit = summary.unit || ''; // 단위가 없을 경우 빈 문자열
                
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
                    <td>${summary.device_id}</td>
                    <td>${summary.sensor_type}</td>
                    <td>${summary.summary_date}</td>
                    <td>${minValueFormatted}</td>
                    <td>${maxValueFormatted}</td>
                    <td>${avgValueFormatted}</td>
                    <td>${summary.data_points_count}</td>
                    <td>${new Date(summary.last_updated).toLocaleString()}</td>
                `;
            });

        } catch (error) {
            console.error('Error fetching overall analysis data:', error);
            loadingMessage.textContent = '데이터를 불러오는 중 오류가 발생했습니다. 서버 로그를 확인하세요.';
            loadingMessage.style.color = 'red';
            // 컬럼 수가 8개이므로 colspan을 8로 변경
            tableBody.innerHTML = '<tr><td colspan="8">데이터 로드 실패</td></tr>';
        } finally {
            if (loadingMessage.style.display !== 'none') {
                 loadingMessage.style.display = 'none';
            }
        }
    }

    fetchOverallAnalysisData();
});