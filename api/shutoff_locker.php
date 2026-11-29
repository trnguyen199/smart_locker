<?php
/**
 * FILE: api/shutoff_locker.php
 * Chức năng: Chỉ dành cho Quản trị Doanh nghiệp (ADMIN).
 * Cho phép ngắt khẩn cấp một ngăn tủ khi gặp sự cố (tắt relay nhiệt, khóa nhận đơn mới, đặt trạng thái ERROR)
 * hoặc khôi phục tủ trở lại trạng thái AVAILABLE sau khi xử lý xong.
 */
declare(strict_types=1);

require_once __DIR__ . '/bootstrap.php';
requireMethod('POST');

$admin = requireAuthUser(true);
$body = getRequestJson();
$lockerId = (int) ($body['locker_id'] ?? 0);
$action = strtolower(trim((string) ($body['action'] ?? 'shutoff')));
$reason = trim((string) ($body['reason'] ?? 'Ngắt tủ khẩn cấp để xử lý sự cố'));

if ($lockerId <= 0) {
    jsonError('Thiếu mã ngăn tủ (locker_id).', 422);
}
if (!in_array($action, ['shutoff', 'restore'], true)) {
    jsonError('Hành động không hợp lệ (chỉ hỗ trợ shutoff hoặc restore).', 422);
}

$now = gmdate('c');

if ($action === 'shutoff') {
    supabaseRequest('PATCH', '/rest/v1/bookings?locker_id=eq.' . $lockerId . '&status=eq.ACTIVE', [
        'status' => 'CANCELLED',
    ]);

    $patchRes = supabaseRequest('PATCH', '/rest/v1/lockers?id=eq.' . $lockerId, [
        'status' => 'ERROR',
        'target_temp' => 25.0,
        'pwm_power' => 0,
        'door_locked' => true,
        'active_category' => null,
        'active_shipper_otp' => null,
        'active_receiver_otp' => null,
        'wrong_attempts' => 0,
        'lockout_until' => null,
        'pending_cmd' => 'SHUTOFF',
        'updated_at' => $now,
    ], ['Prefer: return=representation']);

    if (!$patchRes['ok'] || empty($patchRes['data'])) {
        jsonError('Không tìm thấy ngăn tủ #' . $lockerId, 404);
    }

    $locker = $patchRes['data'][0];
    logAuditEvent($admin['email'], 'COMPANY_ADMIN', 'SHUTOFF_LOCKER', $lockerId, [
        'reason' => $reason,
    ]);

    jsonResponse([
        'ok' => true,
        'message' => 'Đã ngắt Tủ ' . sprintf('%02d', $locker['slot']) . ' (tắt relay nhiệt & khóa đặt đơn mới).',
        'locker' => $locker,
        'mqtt_command' => [
            'cmd' => 'SHUTOFF',
            'locker_id' => $lockerId,
            'slot' => (int) $locker['slot'],
            'mode' => 'OFF',
            'relay_on' => false,
            'timestamp' => time(),
        ],
    ]);
}

supabaseRequest('PATCH', '/rest/v1/alerts?locker_id=eq.' . $lockerId . '&resolved=eq.false', [
    'resolved' => true,
]);

$patchRes = supabaseRequest('PATCH', '/rest/v1/lockers?id=eq.' . $lockerId, [
    'status' => 'AVAILABLE',
    'target_temp' => 25.0,
    'pwm_power' => 0,
    'door_locked' => true,
    'has_item' => false,
    'active_category' => null,
    'active_shipper_otp' => null,
    'active_receiver_otp' => null,
    'wrong_attempts' => 0,
    'lockout_until' => null,
    'online' => true,
    'pending_cmd' => 'REMOTE_LOCK',
    'updated_at' => $now,
], ['Prefer: return=representation']);

if (!$patchRes['ok'] || empty($patchRes['data'])) {
    jsonError('Không khôi phục được ngăn tủ #' . $lockerId, 404);
}

$locker = $patchRes['data'][0];
logAuditEvent($admin['email'], 'COMPANY_ADMIN', 'RESTORE_LOCKER', $lockerId, [
    'reason' => $reason,
]);

jsonResponse([
    'ok' => true,
    'message' => 'Đã khôi phục Tủ ' . sprintf('%02d', $locker['slot']) . ' về trạng thái Trống (sẵn sàng hoạt động).',
    'locker' => $locker,
]);
