"""The SAFE_MANUAL package never removes a historical live trial."""
import sys

if __name__ == '__main__':
    print('SAFE_MANUAL: rollback of old live trials requires the original reviewed runbook', file=sys.stderr)
    sys.exit(2)
