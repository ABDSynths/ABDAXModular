// Adaptador fino: delega en createNoticeService de @abdsynths/shared
// (Components/NoticeService/noticeService.js). No se reimplementa NoticeService.
// Se mantiene la firma local y las clases abdm-* para los tests y consumidores.
import { createNoticeLog, createNoticeService as sharedCreateNoticeService } from '@abdsynths/shared/components/notice-service';
import { t } from '../i18n/abdmI18n.mjs';

export { createNoticeLog };

export function createNoticeService({ doc = globalThis.document, host, autoHideMs = 4500, maxVisible = 3, now = () => Date.now() } = {}) {
  const svc = sharedCreateNoticeService({ doc, host, autoHideMs, maxVisible, now, t, classPrefix: 'abdm-notice', rootClass: 'abdm-notices' });
  return {
    push: (n) => svc.push(n),
    record: (m, s) => svc.record(m, s),
    reportLoadFailure: (f, e, o) => svc.reportLoadFailure(f, e, o),
    list: () => svc.list(),
    getLog: () => svc.getLog(),
    clearLog: () => svc.clearLog(),
    getRoot: () => svc.getRoot(),
    destroy: () => svc.destroy(),
  };
}
