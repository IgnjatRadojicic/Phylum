import { useServerStatus } from '../../hooks/server/useServerStatus';
import ServiceCard from './ServiceCard';

export default function ServiceList() {
	const { data: status } = useServerStatus();
	return <div id="values" className="grid content-start gap-2.5">{status?.services.map(service => <ServiceCard key={service.name} {...service} />)}</div>;
}
