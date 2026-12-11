"""Native delivery receipts for SAFE_MANUAL."""
from pathlib import Path
import os
import sys

from writer_guard import deny_kde_write

prefix = Path(os.environ.get('MONET_KDE_PREFIX') or Path(__file__).resolve().parents[2])
sys.path.insert(0, str(prefix/'lib/monet-kde-wallpaper/integration'))
from consumer import DeliveryConsumer
from contracts import require
from support import identity
from controller import load_generation


class ControllerConsumer(DeliveryConsumer):
    def __init__(self, path, artifact_root, dry_run=True, mode='follow-kde', **kwargs):
        if not dry_run:
            deny_kde_write()
        super().__init__(path, artifact_root)
        self.mode = mode
        self.enabled = True

    def close(self):
        self.enabled = False

    disable = close

    def consume(self, envelope, *context):
        require(self.enabled, 'CONTROLLER_DISABLED')
        receipt = super().consume(envelope, *context)
        selected = next(s for s in envelope['sources']
                        if s['source_id'] == receipt['selected_source_id'])
        loaded = load_generation(selected['producer_current_json'])
        require(loaded[0]['generation'] == selected['producer_generation']
                and loaded[0]['source_sha256'] == receipt['selected_file_sha256'],
                'CONTROLLER_RECEIPT_CHANGED')
        action = {'status':'VALIDATED_DRY_RUN', 'controller_receipt_version':2,
                  'mode':self.mode, 'applied':False}
        value = {**receipt, 'contract':'monet-kde.native-controller-result', 'version':1,
                 'delivery_receipt':receipt, 'controller':action, 'delivery_mode':'dry-run',
                 'applied':False, 'status':'CONTROLLER_VALIDATED_DRY_RUN'}
        return {**value, 'controller_result_id':identity(value)}


def main():
    from runner import main as run
    return run(consumer_factory=ControllerConsumer)
