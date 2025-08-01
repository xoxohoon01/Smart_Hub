// public/js/devices-page.js (예시)
document.addEventListener('DOMContentLoaded', async () => {
    const deviceListContainer = document.getElementById('device-list');
    const loadingMessage = document.getElementById('loading-message');

    try {
        const response = await fetch('/api/devices'); // app.js의 /api/devices 엔드포인트 호출
        if (!response.ok) {
            throw new Error(`HTTP error! status: ${response.status}`);
        }
        const devices = await response.json(); //

        loadingMessage.style.display = 'none'; // 로딩 메시지 숨김

        if (devices.length === 0) {
            deviceListContainer.innerHTML = '<p>등록된 장치가 없습니다.</p>';
            return;
        }

        devices.forEach(device => {
            const deviceCard = document.createElement('a'); // a 태그로 카드 생성
            deviceCard.href = `/individual-monitor.html?deviceId=${device.device_id}`; // 개별 모니터링 페이지로 연결
            deviceCard.className = 'device-card';
            deviceCard.innerHTML = `
                <h2>${device.device_id}</h2>
                <p>이름: ${device.device_name || '알 수 없음'}</p>
                <p>위치: ${device.location || '알 수 없음'}</p>
                <p>등록일: ${device.registered_date ? new Date(device.registered_date).toLocaleDateString() : 'N/A'}</p>
            `;
            // 위 버튼을 추가하여 분석 페이지로 가는 링크를 별도로 만들고, 기본 클릭은 모니터링으로 가게 했습니다.
            // 필요에 따라 'a' 태그의 href를 device-analysis.html로 하고, 모니터링 버튼을 따로 만들 수도 있습니다.

            deviceListContainer.appendChild(deviceCard);
        });

    } catch (error) {
        console.error('장치 목록을 불러오는 중 오류 발생:', error);
        loadingMessage.textContent = '장치 목록을 불러오는 데 실패했습니다.';
        loadingMessage.style.color = 'red';
    }
});